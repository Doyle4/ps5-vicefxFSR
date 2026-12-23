/* m2inj.c - launch-time injector for the RegisterBuffers2 ride-along (2026-11-26, AI-assisted).
 *
 * The game restarts (new pid) on rest/wake and on display changes, so we cannot arm an already-running instance before it
 * registers. Instead: run this first. It polls fast for the game process, and the instant one appears with its dynamic
 * link ready, it installs the ride-along hook - aiming to beat the game's own startup RegisterBuffers2. Then it waits for
 * that registration, reports whether our buffers appended, and restores.
 *
 * Owner flow: close the game, run this, then launch the game. One run does it.
 */
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/sysctl.h>
#include <sys/user.h>

#include <ps5/kernel.h>
#include <ps5/klog.h>
#include <ps5/mdbg.h>

#include "reghook_blob.h"
#include "reg_shared.h"
#include "fw_profiles.h"
#include "proc_write.h"
#include "../one/game_build.h" /* the game builds known; GB(address of 01.002.001) = its place in the running one */
#ifdef M2INJ_STAGE
#include "stage_blob.h"   /* VI-Patch step 2: the first stage's blob (one copy; the stage goes on the GOT slot) */
#include "stage_shared.h" /* struct m2inj_stage_in, STAGE_MAGIC / STAGE_PLACEHOLDER / STAGE_VA_SHARED */
#endif

#define AUTHID_DEBUGGER UINT64_C(0x4800000000010003)
#define VA_REG_STUB 0x8f678e0u
#define VA_REG_GOT 0xa3eaa28u
#define VA_CAVE 0x8f6a000u
#define VA_CAVE_END 0x8f6c000u
#define VA_DATA 0xe7c6000u
#define VA_EBOOT_END 0xe7c8000u
#define BUF_BYTES 33423360ULL
/* NBUF = how many of OUR buffers we append to the game's 2 (total registered = 2 + NBUF). 4 is the
 * frame loop's need (2 gen/real pairs) and the proven 11.40 value. On 13.00 that total (6) blanks
 * video-out; build -DNBUF=1..3 to bisect the count where the picture survives (diagnostic: the
 * frame loop needs 4, so a working low count means the limit, not a usable config). Capped at 6 by
 * the reghook blob and by the shared struct's arrays. */
/* NBUF / MOD_MEM_TYPE / REGHOOK_ALLOC: -D overrides of the firmware row (fw_profiles.h), for diagnostic builds */
static const struct fw_profile *g_fw; /* picked in main() */
static unsigned g_nbuf(void) {
#ifdef NBUF
    return NBUF;
#else
    return g_fw ? g_fw->nbuf : 4;
#endif
}
#define POLL_MS 30
#define WAIT_LAUNCH_S 120
/* how long main() watches for the launch: WAIT_LAUNCH_S, or < 0 = no limit (the one payload sets that when the
 * auto-launcher armed it: it is sent before the game starts and waits for whenever the player launches it) */
int m2inj_wait_launch_s = WAIT_LAUNCH_S;
#define WAIT_REG_S 90

typedef struct app_info {
    uint32_t app_id;
    uint64_t unknown1;
    uint32_t app_type;
    char title_id[10];
    char unknown2[0x3c];
} app_info_t;
int sceKernelGetAppInfo(pid_t pid, app_info_t *info);

#ifdef M2INJ_LOG
/* the one payload (native/one) defines this: every m2inj line also goes to its loader log, which players can read */
void M2INJ_LOG(const char *line);
#endif
/* the one payload's fsync'd early marks (native/one/early_mark.h, earlymark-1219); nothing in m2r's own build */
#ifdef M2INJ_MARK
void M2INJ_MARK(const char *step);
#define M2_MARK(step) M2INJ_MARK(step)
#else
#define M2_MARK(step) ((void)0)
#endif
static void out(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void out(const char *fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    fputs(line, stdout);
    fflush(stdout);
    klog_printf("m2inj: %s", line);
#ifdef M2INJ_LOG
    M2INJ_LOG(line);
#endif
}
static void sleep_ms(long ms) {
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}
static void raise_rights(void) {
    static const uint8_t caps[16] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                                     0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    const pid_t self = getpid();
    if (kernel_get_ucred_authid(self) != AUTHID_DEBUGGER) {
        (void)kernel_set_ucred_authid(self, AUTHID_DEBUGGER);
        (void)kernel_set_ucred_caps(self, caps);
    }
}
static pid_t find_game(void) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t len = 0;
    if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0 || len == 0)
        return -1;
    len += len / 4;
    uint8_t *buf = malloc(len);
    if (!buf || sysctl(mib, 4, buf, &len, NULL, 0) != 0) {
        free(buf);
        return -1;
    }
    pid_t found = 0;
    for (uint8_t *p = buf; p + sizeof(int) <= buf + len;) {
        const struct kinfo_proc *ki = (const struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0)
            break;
        app_info_t ai;
        memset(&ai, 0, sizeof(ai));
        if (sceKernelGetAppInfo(ki->ki_pid, &ai) == 0 && strstr(ki->ki_comm, "eboot") != NULL)
            for (size_t o = 0; o + 9 <= sizeof(ai); o++)
                {
                    const int t = gb_title_index((const char *)&ai + o);
                    if (t >= 0)
                        found = ki->ki_pid, g_gb_title = t;
                }
        p += ki->ki_structsize;
    }
    free(buf);
    return found;
}
/* While no game with a known title ID is found: name what does run, once per title ID - a game under another title ID (another
 * region, a repack) or ours under another process name would otherwise be a silent wait. Read-only. */
static int looks_like_title_id(const char *s) {
    for (int k = 0; k < 4; k++)
        if (s[k] < 'A' || s[k] > 'Z')
            return 0;
    for (int k = 4; k < 9; k++)
        if (s[k] < '0' || s[k] > '9')
            return 0;
    return memcmp(s, "NPXS", 4) != 0; /* system apps */
}
static void report_other_games(void) {
    static char seen[6][10];
    static int nseen;
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t len = 0;
    if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0 || len == 0)
        return;
    len += len / 4;
    uint8_t *buf = malloc(len);
    if (!buf || sysctl(mib, 4, buf, &len, NULL, 0) != 0) {
        free(buf);
        return;
    }
    for (uint8_t *p = buf; p + sizeof(int) <= buf + len;) {
        const struct kinfo_proc *ki = (const struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0)
            break;
        app_info_t ai;
        memset(&ai, 0, sizeof(ai));
        const int air = sceKernelGetAppInfo(ki->ki_pid, &ai);
        if (air != 0 && strstr(ki->ki_comm, "eboot") != NULL) {
            static pid_t unread[6];
            static int nunread;
            int known = 0;
            for (int k = 0; k < nunread; k++)
                known |= unread[k] == ki->ki_pid;
            if (!known && nunread < 6) {
                unread[nunread++] = ki->ki_pid;
                out("an eboot process (pid %d, \"%.19s\") is running, but its app info cannot be read (rc %#x): it "
                    "cannot be recognised as the game\n", (int)ki->ki_pid, ki->ki_comm, (unsigned)air);
            }
        }
        if (air == 0 && looks_like_title_id(ai.title_id)) {
            const int ours = gb_title_index(ai.title_id) >= 0, eboot = strstr(ki->ki_comm, "eboot") != NULL;
            int known = 0;
            for (int k = 0; k < nseen; k++)
                known |= memcmp(seen[k], ai.title_id, 9) == 0;
            if ((eboot && !ours) || (ours && !eboot)) {
                if (!known && nseen < 6) {
                    memcpy(seen[nseen], ai.title_id, 9);
                    seen[nseen++][9] = 0;
                    if (ours)
                        out("%.9s is running as \"%.19s\" (pid %d), not as an eboot process: not recognised as the game\n",
                            ai.title_id, ki->ki_comm, (int)ki->ki_pid);
                    else
                        out("a game is running with title ID %.9s (pid %d): this build only knows " GB_KNOWN_TEXT GB_KNOWN_MORE
                            ", nothing is done to it\n", ai.title_id, (int)ki->ki_pid);
                }
            }
        }
        p += ki->ki_structsize;
    }
    free(buf);
}
static int proc_alive(pid_t pid) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, (int)pid};
    static unsigned char buf[8192];
    size_t len = sizeof(buf);
    return (sysctl(mib, 4, buf, &len, NULL, 0) == 0 && len != 0 && ((struct kinfo_proc *)buf)->ki_pid == pid);
}
static int proc_stopped(pid_t pid) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, (int)pid};
    static unsigned char buf[8192];
    size_t len = sizeof(buf);
    if (sysctl(mib, 4, buf, &len, NULL, 0) != 0 || len == 0)
        return -1;
    return ((struct kinfo_proc *)buf)->ki_stat == 4;
}
static int rd(pid_t pid, uintptr_t addr, void *dst, size_t n) {
    memset(dst, 0, n);
    return mdbg_copyout(pid, (intptr_t)addr, dst, n);
}
static int wr(pid_t pid, uintptr_t addr, const void *src, size_t n) {
    uint8_t tmp[16];
    if (n <= sizeof(tmp)) {
        if (proc_copyin_paged(kernel_proc_copyin, pid, src, addr, n) == 0 && rd(pid, addr, tmp, n) == 0 &&
            memcmp(tmp, src, n) == 0)
            return 0;
        if (proc_copyin_paged(mdbg_copyin, pid, src, addr, n) == 0 && rd(pid, addr, tmp, n) == 0 &&
            memcmp(tmp, src, n) == 0)
            return 0;
        return -1;
    }
    uint8_t *back = malloc(n);
    if (!back)
        return -1;
    int ok = (proc_copyin_paged(kernel_proc_copyin, pid, src, addr, n) == 0 && rd(pid, addr, back, n) == 0 &&
              memcmp(back, src, n) == 0);
    if (!ok)
        ok = (proc_copyin_paged(mdbg_copyin, pid, src, addr, n) == 0 && rd(pid, addr, back, n) == 0 &&
              memcmp(back, src, n) == 0);
    free(back);
    return ok ? 0 : -1;
}
static int set_got(pid_t pid, uintptr_t got, uint64_t value) {
    int stopped = (kill(pid, SIGSTOP) == 0);
    if (stopped)
        for (int i = 0; i < 50 && proc_stopped(pid) != 1; i++)
            sleep_ms(2);
    const int r = wr(pid, got, &value, 8);
    if (stopped)
        for (int i = 0; i < 10; i++) {
            kill(pid, SIGCONT);
            sleep_ms(3);
            if (proc_stopped(pid) == 0)
                break;
        }
    return r;
}
static uintptr_t lib_sym(pid_t pid, const char *const *libs, int nlibs, const char *sym) {
    for (int i = 0; i < nlibs; i++) {
        uint32_t h = 0;
        if (kernel_dynlib_handle(pid, libs[i], &h) == 0) {
            const intptr_t a = kernel_dynlib_dlsym(pid, h, sym);
            if (a)
                return (uintptr_t)a;
        }
    }
    return 0;
}

#ifdef M2INJ_VERIFY
/* the one payload (native/one) defines this: 1 = the game's code is the build these addresses are for */
int M2INJ_VERIFY(int pid, uintptr_t base);
#endif
#ifdef M2INJ_PATCH
/* the one payload (native/one/patches.inc) defines this: apply the game patches switched on, once per new game process
 * and before anything else (the game check included); 0 = the game's code is not readable yet, < 0 = its code is no build
 * this payload knows (said in the log): nothing is written into it */
int M2INJ_PATCH(int pid);
#endif
#ifdef M2INJ_STAGE
/* the one payload (native/one codemem.inc): VI-Patch step 2's code memory. M2INJ_STAGE sets up the first stage (the
 * image file + stage_shared) and returns its place in the code padding, or 0 = step 1 (mode OFF / no room). When it
 * returns a place, the first stage goes on the GOT slot instead of the launch hook. M2INJ_STAGE_POLL runs the handshake
 * in the registration wait: 1 = answered (go on), 0 = still waiting, < 0 = the stage went to the game's own function
 * (no frame generation this launch, main returns 5). */
uintptr_t M2INJ_STAGE(int pid, uintptr_t base, const struct m2inj_stage_in *in);
int M2INJ_STAGE_POLL(int pid, uintptr_t base);
static int g_hook_is_stage; /* the first stage is on the GOT slot (the handshake is polled, the watch is its bytes) */
/* stage_shared lies inside reg_shared's footprint (sizeof 0x1368: h2[64]) but above the hook's log (REG_H2_MAX entries):
 * try_install's staging write goes around it. If either moves, that write must be looked at again. */
_Static_assert(STAGE_VA_SHARED - VA_DATA >= __builtin_offsetof(struct reg_shared, h2) +
                                               REG_H2_MAX * sizeof(((struct reg_shared *)0)->h2[0]),
               "stage_shared overlaps the launch hook's allocation log");
_Static_assert(STAGE_VA_SHARED - VA_DATA + sizeof(struct stage_shared) <= sizeof(struct reg_shared),
               "stage_shared is no longer inside reg_shared's footprint: try_install's split write would underflow");
#endif

/* Try to install the hook on `pid`. Returns 1 if installed (or already ours), 0 if the process is not ready yet,
 * -1 (M2INJ_VERIFY builds only) if the game is not the build these addresses are for - nothing written. */
static const char *g_why = ""; /* why the last try_install said "not ready yet" (the wait loop reports it) */
/* what try_install wrote, for the wait loop's watch (issue #2): the hook's bytes at g_hook_at, the GOT slot and the
 * game's own RegisterBuffers2 it held */
static const uint8_t *g_hook_bytes;
static uintptr_t g_hook_at, g_hook_base, g_hook_got;
static uint64_t g_hook_orig;
static unsigned g_hook_len;
static int try_install(pid_t pid, uintptr_t *data_out) {
    const uintptr_t base = (uintptr_t)kernel_dynlib_mapbase_addr(pid, 0);
    if (!base) {
        g_why = "its image base cannot be read yet";
        return 0;
    }
    uint8_t stub[6];
    if (rd(pid, base + GB(VA_REG_STUB), stub, 6) != 0) {
        g_why = "its code cannot be read (the RegisterBuffers2 stub)";
        return 0;
    }
    if (stub[0] != 0xff || stub[1] != 0x25) {
        g_why = "the RegisterBuffers2 stub is not the expected jump (another game version?)";
        return 0;
    }
    int32_t disp = 0;
    memcpy(&disp, stub + 2, 4);
    const uintptr_t got = base + GB(VA_REG_STUB) + 6 + (intptr_t)disp;
    if (got != base + GB(VA_REG_GOT)) {
        g_why = "the RegisterBuffers2 stub jumps through another slot (another game version?)";
        return 0;
    }
#ifdef M2INJ_CAVE
    /* the one payload (v0.6, cave.inc): the blob's place in the text padding, around other mods already there - its
     * usual 0x8f6a000 when free. 0 = no room left (the game check below says why and refuses). */
    const uintptr_t cave_at = M2INJ_CAVE((int)pid, base);
    const uintptr_t cave = cave_at ? cave_at : base + GB(VA_CAVE), data = base + GB(VA_DATA);
#else
    const uintptr_t cave = base + GB(VA_CAVE), data = base + GB(VA_DATA);
#endif
    uint64_t cur = 0;
    if (rd(pid, got, &cur, 8) != 0) {
        g_why = "its RegisterBuffers2 slot cannot be read";
        return 0;
    }
    *data_out = data;
    if (cur == cave)
        return 1; /* already hooked */
    if (!cur || (cur >= base && cur < base + GB(VA_EBOOT_END))) {
        g_why = "RegisterBuffers2 is not linked yet (normal for the first moments of a launch)";
        return 0; /* GOT not linked yet */
    }
#ifdef M2INJ_VERIFY
    if (!M2INJ_VERIFY((int)pid, base))
        return -1;
#endif

    const char *const kl[] = {"libkernel.sprx", "libkernel_sys.sprx", "libkernel_web.sprx"};
    const uintptr_t fa = lib_sym(pid, kl, 3, "sceKernelAllocateDirectMemory");
    const uintptr_t fm = lib_sym(pid, kl, 3, "sceKernelMapDirectMemory");
    const uintptr_t fmm = lib_sym(pid, kl, 3, "mmap"); /* CPU/flexible memory for the module region */
    const uintptr_t fdms = lib_sym(pid, kl, 3, "sceKernelGetDirectMemorySize");
    const uintptr_t fav = lib_sym(pid, kl, 3, "sceKernelAvailableDirectMemorySize");
    const uintptr_t fmp = lib_sym(pid, kl, 3, "mprotect");
    if (!fa || !fm) {
        g_why = "the game's memory functions cannot be found";
        return 0;
    }

    static uint8_t blob[VA_CAVE_END - VA_CAVE];
    memcpy(blob, reghook_blob, reghook_blob_len);
    int nph = 0;
    for (unsigned i = 0; i + 8 <= reghook_blob_len; i++) {
        uint64_t v;
        memcpy(&v, blob + i, 8);
        if (v == REG_PLACEHOLDER) {
            uint64_t da = data;
            memcpy(blob + i, &da, 8);
            nph++;
        }
    }
    if (nph < 1) {
        out("ABORT: placeholder x%d (need >=1)\n", nph);
        return 0;
    }
    out("blob placeholders patched: %d\n", nph);
    struct reg_shared s;
    memset(&s, 0, sizeof(s));
    s.magic = REG_MAGIC;
    s.orig_register = cur;
    s.fn_alloc = fa;
    s.fn_map = fm;
    s.fn_mmap = fmm;
    s.fn_dms = fdms;
    s.fn_avail = fav;
    /* The 6.2 GiB startup allocation goes through a second direct-memory implementation (GOT slot
     * base+REG_VA_GOT2). Use the slot's live resolved value if it is resolved now. If it is still lazy (or
     * points into the eboot), leave fn_alloc2 = 0: the reghook re-reads the slot at registration and skips
     * hook2 if it is still unresolved. The old fallback, 0x800299610, was 13.00's system-library address -
     * on any other firmware (11.60) it is a wild jump at the game's 6.2 GiB allocation. Without hook2 the
     * module region + pool are taken late by the SetFlip hook (threadblob a_sf), the 11.40 path. */
    uint64_t v2 = 0;
    (void)rd(pid, base + GB(REG_VA_GOT2), &v2, 8);
    s.fn_alloc2 = fw_alloc2_at_arm(g_fw, v2, base, GB(REG_VA_EBOOT_END));
    out("second allocator GOT %#lx = %#lx -> fn_alloc2 %#lx (%s)\n", (unsigned long)(base + GB(REG_VA_GOT2)),
        (unsigned long)v2, (unsigned long)s.fn_alloc2,
        !s.fn_alloc2 ? "unresolved: re-read at registration" : s.fn_alloc2 == v2 ? "resolved" : "firmware fallback");

    s.fn_mprotect = fmp;
    s.got2 = base + GB(REG_VA_GOT2);
    s.hook2_addr = cave + REG_HOOK2_OFF;
    s.want_expand = 1;
    s.nbuf = g_nbuf();
    s.buf_bytes = BUF_BYTES;
#ifdef MIRROR_REC
    s.mirror_rec = 1; /* our appended record copies the game's buffer-0 record fields (13.00 diag) */
#endif
    /* 13.00: the SetFlip hook (threadblob a_sf, the game's flip thread) allocates the module region +
     * pool LATE, where it works and doesn't starve the game. So the reghook allocates NOTHING here
     * (an early direct alloc black-screens, and a big one crashes the game). -DREGHOOK_ALLOC=1 re-enables
     * the old early pre-alloc. */
    s.want_mod_region = g_fw->want_mod_region;
#ifdef REGHOOK_ALLOC
    s.want_mod_region = 1;
#endif
    /* module-region memory: DIRECT of this type (the driver needs GPU-window memory, handoff fix #1);
     * 0xFF = mmap/CPU. 12 = the proven 11.40 recipe and what PS5SX2 uses on this console for CPU-heavy
     * memory and JIT code. 2 (the 13.00-native workaround) is NOT CPU-cached here: under the backport
     * shim the module's code ran ~15x slow from it (76 compiles ~3 min vs ~11 s on 11.40, run
     * fg60-run4). Under the shim type 12 keeps the picture (bp_helper protects scan-out); natively
     * any early direct alloc black-screened 13.00. Build -DMOD_MEM_TYPE=N to try another. */
#ifdef MOD_MEM_TYPE
    s.mod_mem_type = MOD_MEM_TYPE;
#else
    s.mod_mem_type = g_fw->mod_mem_type;
#endif
#ifdef NO_LATE_ALLOC
    s.late_done = 1; /* control build: hook2 only logs the game's requests, it allocates nothing of ours */
#endif
#ifdef M2INJ_STAGE
    /* VI-Patch step 2: when code memory may be used at this launch, set up the first stage (the image file +
     * stage_shared, built by the one payload) and put the stage on the GOT slot instead of the launch hook. The launch
     * hook and the module loader then run from a block the stage maps and fills from the image. 0 = step 1 below. */
    {
        struct m2inj_stage_in in;
        in.orig = cur;
        in.fn_alloc = fa;
        in.fn_map = fm;
        in.fn_open = lib_sym(pid, kl, 3, "open");
        in.fn_read = lib_sym(pid, kl, 3, "read");
        in.fn_close = lib_sym(pid, kl, 3, "close");
        in.fn_usleep = lib_sym(pid, kl, 3, "sceKernelUsleep");
        const uintptr_t stage_at =
            (in.fn_open && in.fn_read && in.fn_close && in.fn_usleep) ? M2INJ_STAGE((int)pid, base, &in) : 0;
        if (stage_at) {
            s.hook2_addr = 0; /* the handshake writes it once the block is executable (the block's address) */
            static uint8_t sblob[STAGE_MAX];
            if (stage_blob_len > sizeof(sblob)) {
                g_why = "the first stage is larger than its budget";
                return 0;
            }
            memcpy(sblob, stage_blob, stage_blob_len);
            int sph = 0;
            for (unsigned i = 0; i + 8 <= stage_blob_len; i++) {
                uint64_t v;
                memcpy(&v, sblob + i, 8);
                if (v == STAGE_PLACEHOLDER) {
                    uint64_t sa = base + GB(STAGE_VA_SHARED);
                    memcpy(sblob + i, &sa, 8);
                    sph++;
                }
            }
            if (sph < 1) {
                out("ABORT: first-stage placeholder x%d (need >=1)\n", sph);
                return 0;
            }
            /* reg_shared as step 1 writes it, less stage_shared's 256 bytes. sizeof(struct reg_shared) is 0x1368
             * (h2[64]; the hook logs only REG_H2_MAX entries, below 0xb00), so the whole struct runs over stage_shared
             * at page offset 0xc40 (h2[35..39], zeros here), which one_stage_setup has just written. Written whole
             * (all10 to all12), it zeroed stage_shared: at the game's first registration the stage read target 0,
             * skip_load 0 (even under the alloc test) and fn_alloc 0, and called address 0. */
            const size_t so = STAGE_VA_SHARED - VA_DATA, se = so + sizeof(struct stage_shared);
            if (wr(pid, data, &s, so) != 0 || wr(pid, data + se, (const uint8_t *)&s + se, sizeof(s) - se) != 0 ||
                wr(pid, stage_at, sblob, stage_blob_len) != 0) {
                g_why = "writing the first stage into the game failed";
                return 0;
            }
            /* never point the GOT slot at the stage unless its struct reads back whole; otherwise step 1 below */
            struct stage_shared chk;
            memset(&chk, 0, sizeof(chk));
            const int whole = rd(pid, base + GB(STAGE_VA_SHARED), &chk, sizeof(chk)) == 0 && chk.magic == STAGE_MAGIC &&
                              chk.orig == cur && chk.fn_alloc == in.fn_alloc && chk.fn_usleep == in.fn_usleep;
            if (whole) {
                if (set_got(pid, got, stage_at) != 0) {
                    g_why = "pointing RegisterBuffers2 at the first stage failed";
                    return 0;
                }
                g_hook_bytes = sblob, g_hook_at = stage_at, g_hook_base = base, g_hook_got = got, g_hook_orig = cur;
                g_hook_len = stage_blob_len;
                g_hook_is_stage = 1;
                out("hooked pid %d via the first stage at %#lx (code memory)\n", (int)pid,
                    (unsigned long)(stage_at - base));
                return 1;
            }
            out("code memory: stage_shared did not read back whole after the writes (magic %#llx, orig %#llx) - the "
                "first stage is not used at this launch; the launch hook goes in as with code memory off\n",
                (unsigned long long)chk.magic, (unsigned long long)chk.orig);
            s.hook2_addr = cave + REG_HOOK2_OFF;
        }
    }
#endif
    if (wr(pid, data, &s, sizeof(s)) != 0 || wr(pid, cave, blob, reghook_blob_len) != 0) {
        g_why = "writing the hook into the game failed";
        return 0;
    }
    if (set_got(pid, got, cave) != 0) {
        g_why = "pointing RegisterBuffers2 at the hook failed";
        return 0;
    }
    g_hook_bytes = blob, g_hook_at = cave, g_hook_base = base, g_hook_got = got, g_hook_orig = cur;
    g_hook_len = reghook_blob_len;
    out("hooked pid %d (installed before/at startup)\n", pid);
    return 1;
}

int main(void) {
    if (m2inj_wait_launch_s < 0)
        out("m2inj: launch-time injector, armed: waiting for the game launch (no time limit)...\n");
    else
        out("m2inj: launch-time injector. Close the game, then launch it now. Waiting up to %d s...\n",
            m2inj_wait_launch_s);
    M2_MARK("m2inj raise_rights");
    raise_rights();
    M2_MARK("m2inj fw_profile");
    const uint32_t fw = kernel_get_fw_version();
    g_fw = fw_profile_for(fw);
    char list[160] = ""; /* the rows this build has, from the table itself */
    for (size_t i = 0; i < sizeof(FW_PROFILES) / sizeof(FW_PROFILES[0]); i++)
        snprintf(list + strlen(list), sizeof(list) - strlen(list), "%s%s", i ? ", " : "", FW_PROFILES[i].name);
    if (!g_fw) {
        /* "has no profile in fw_profiles.h" is the auto-launcher's stop marker: keep it in this line */
        out("firmware %#x has no profile in fw_profiles.h (%s; rows: %s): nothing done\nm2inj: done\n", fw,
            (fw & 0xffff0000u) ? "this build refuses untested firmware" : "the firmware version could not be read",
            list);
        return 3; /* M2INJ_NO_PROFILE: the one payload explains it */
    }
    if (g_fw == &FW_GENERIC)
        out("firmware %#x: no row in fw_profiles.h (rows: %s) - UNTESTED firmware, trying the generic recipe (the one "
            "every row uses: %u buffers, memory type %u). Please report how it goes.\n",
            fw, list, (unsigned)g_fw->nbuf, (unsigned)g_fw->mod_mem_type);
    else
        out("firmware %#x -> profile %s%s\n", fw, g_fw->name, g_fw->tested ? "" : " (UNTESTED on this firmware)");
    pid_t hooked = 0;
    uintptr_t data = 0;
    const int forever = m2inj_wait_launch_s < 0;
    const int iters = forever ? 0 : m2inj_wait_launch_s * 1000 / POLL_MS;
#ifdef M2INJ_PATCH
    pid_t patched = 0;
#endif
    pid_t seen_pid = 0;
    int seen_at = 0;
    M2_MARK("m2inj launch_wait");
    for (int i = 0; (forever || i < iters) && !hooked; i++) {
        pid_t pid = find_game();
        if (pid <= 0 && i % (2000 / POLL_MS) == 0)
            report_other_games();
        if (pid > 0 && pid != seen_pid) {
            M2_MARK("m2inj game_seen");
            seen_pid = pid;
            seen_at = i;
        }
        /* a found game normally takes ~150 ms to hook: past 5 s say why not, then every 30 s (else a silent wait) */
        const int since = pid > 0 ? (i - seen_at) * POLL_MS : 0;
        const int tell = pid > 0 && since >= 5000 && (since - 5000) % 30000 < POLL_MS;
#ifdef M2INJ_PATCH
        if (pid > 0 && pid != patched) {
            if (i == seen_at)
                M2_MARK("m2inj game_patches");
            const int pr = M2INJ_PATCH((int)pid);
            if (pr < 0) {
                out("not a game build this payload knows (the game check line says which it knows): nothing written.\n"
                    "m2inj: done\n");
                return 2;
            }
            if (!pr) {
                if (tell)
                    out("found the game (pid %d) %d s ago, but its code cannot be read yet for the game patches - still "
                        "trying\n", (int)pid, since / 1000);
                sleep_ms(POLL_MS);
                continue;
            }
            patched = pid;
        }
#endif
        if (pid > 0 && i == seen_at)
            M2_MARK("m2inj try_install");
        const int t = pid > 0 ? try_install(pid, &data) : 0;
        if (t < 0) {
            out("the game check refused it (the game check lines say why): nothing written. Close the game and send this "
                "again.\nm2inj: done\n");
            return 2;
        }
        if (t > 0)
            hooked = pid;
        else {
            if (tell)
                out("found the game (pid %d) %d s ago; the launch hook cannot go in yet: %s - still trying\n", (int)pid,
                    since / 1000, g_why);
            sleep_ms(POLL_MS);
        }
        if (!forever && i % (8000 / POLL_MS) == (8000 / POLL_MS) - 1)
            out("...still watching for a fresh game launch (%ds)\n", (i + 1) * POLL_MS / 1000);
    }
    if (!hooked) {
        out("no game process became hookable in time\nm2inj: done\n");
        return 1;
    }
    M2_MARK("m2inj hooked, registration wait");
    out("waiting for the game's startup registration (up to %d s)...\n", WAIT_REG_S);
    struct reg_shared s;
    const int riters = WAIT_REG_S * 1000 / POLL_MS;
    static uint8_t now[VA_CAVE_END - VA_CAVE];
    for (int i = 0; i < riters; i++) {
        if (!proc_alive(hooked)) {
            out("the game process ended before registering\nm2inj: done\n");
            return 1;
        }
#ifdef M2INJ_STAGE
        /* VI-Patch step 2: the first stage's handshake. < 0 = it went to the game's own function (no frame generation
         * this launch); the one payload's codemem.inc has reported why in the "code memory" lines. */
        if (g_hook_is_stage && M2INJ_STAGE_POLL((int)hooked, g_hook_base) < 0) {
            out("code memory: the game runs its own display registration at this launch - frame generation is off this "
                "launch\nm2inj: done\n");
            return 5;
        }
#endif
        rd(hooked, data, &s, sizeof(s));
        if (s.seen_calls > 0)
            break;
        /* issue #2: another patcher (the PS Patch System writes the entries switched on in its settings after us) can
         * write into the game's code padding over the hook. Until the game's first call, a changed hook is caught
         * here and the game's own RegisterBuffers2 put back, so the game starts without frame generation instead of
         * crashing in half-overwritten code. Compared only on a good read (rd zero-fills a failed one). */
        if (g_hook_len && g_hook_len <= sizeof(now) && rd(hooked, g_hook_at, now, g_hook_len) == 0 &&
            memcmp(now, g_hook_bytes, g_hook_len) != 0) {
            unsigned a = 0, b = g_hook_len;
            while (a < b && now[a] == g_hook_bytes[a])
                a++;
            while (b > a && now[b - 1] == g_hook_bytes[b - 1])
                b--;
            /* Did another patcher overwrite live code, or is the game's address space gone? proc_alive is not enough:
             * a dying or zombie process still reports running (the all12 run: pid live, yet code reads 0, stage_shared
             * unreadable, the GOT write failed). Judge by what is actually readable and writable - the changed bytes,
             * stage_shared and the GOT slot. In the staging path stage_shared also says how far the first stage got. */
            int shared_ok = 0;
#ifdef M2INJ_STAGE
            const int is_stage = g_hook_is_stage;
            if (is_stage) {
                struct stage_shared ss;
                shared_ok = rd(hooked, g_hook_base + GB(STAGE_VA_SHARED), &ss, sizeof(ss)) == 0 && ss.magic == STAGE_MAGIC;
                if (shared_ok)
                    out("code memory: when the first stage's bytes changed - stage_shared state %d calls %llu (alloc rc "
                        "%#x, map rc %#x at %#llx, open %lld, read %llu of %llu, target %#llx)\n",
                        (int)ss.state, (unsigned long long)ss.calls, (unsigned)(uint32_t)ss.alloc_rc,
                        (unsigned)(uint32_t)ss.map_rc, (unsigned long long)ss.base, (long long)ss.open_rc,
                        (unsigned long long)ss.got, (unsigned long long)ss.image_bytes, (unsigned long long)ss.target);
                else
                    out("code memory: when the first stage's bytes changed - stage_shared could not be read (the game's "
                        "address space is going away)\n");
            }
#else
            const int is_stage = 0;
#endif
            /* the changed region read back as all zeros = a dead read, not another patcher's code */
            int zeros = 1;
            for (unsigned k = 0; k < g_hook_len; k++)
                if (now[k]) {
                    zeros = 0;
                    break;
                }
            /* put the game's own function back; whether the write lands also says if the address space is still there */
            const int got_ok = set_got(hooked, g_hook_got, g_hook_orig) == 0;
            const int gone = zeros || !got_ok || (is_stage && !shared_ok);
            rd(hooked, data, &s, sizeof(s));
            out("%s's code changed after it went in: game code %#lx..%#lx (of %#lx..%#lx) differs, first change at "
                "+%#x (0x%02x -> 0x%02x)\n",
                is_stage ? "the first stage" : "the launch hook", (unsigned long)(g_hook_at - g_hook_base + a),
                (unsigned long)(g_hook_at - g_hook_base + b), (unsigned long)(g_hook_at - g_hook_base),
                (unsigned long)(g_hook_at - g_hook_base + g_hook_len), (unsigned)a, (unsigned)g_hook_bytes[a],
                (unsigned)now[a]);
            if (gone)
                out("the game's address space is gone (changed bytes read %s, the GOT write %s%s%s): it crashed or "
                    "exec'd during startup, not an overwrite; its RegisterBuffers2 was not restored (seen_calls %lu)\n"
                    "m2inj: done\n",
                    zeros ? "all 0x00" : "non-zero", got_ok ? "succeeded" : "failed",
                    is_stage ? (shared_ok ? ", stage_shared readable" : ", stage_shared unreadable") : "",
                    proc_alive(hooked) ? "; the pid still reports running (dying or zombie)" : "; the pid has ended",
                    (unsigned long)s.seen_calls);
            else
                out("another patcher wrote over it while the game runs (the PS Patch System writes the entries switched "
                    "on in its settings after frame generation's code goes in); the game's own RegisterBuffers2 is back "
                    "in its slot: the game runs without frame generation this launch (seen_calls %lu)\nm2inj: done\n",
                    (unsigned long)s.seen_calls);
            return 4;
        }
        sleep_ms(POLL_MS);
        if (i % (8000 / POLL_MS) == (8000 / POLL_MS) - 1)
            out("...hooked pid %d, waiting for its registration (%ds)\n", hooked, (i + 1) * POLL_MS / 1000);
    }
#ifdef M2INJ_STAGE
    /* VI-Patch step 2: settle the first stage's handshake before going on. The stage looks for the answer every 1 ms,
     * so the launch hook it jumps to has usually bumped seen_calls by the time the loop above reads it, and the loop
     * ends with the stage's target never read back (all15: "the game asked", "executable", then seen_calls 1 - no
     * "IN USE", the module loader went to the padding and the launch stayed in flight). With seen_calls > 0 the stage
     * has set its target, so the first poll here decides; the poll returns the same result once decided. */
    if (g_hook_is_stage) {
        int st = 0;
        for (int k = 0; k < 1000 / POLL_MS && (st = M2INJ_STAGE_POLL((int)hooked, g_hook_base)) == 0; k++)
            sleep_ms(POLL_MS);
        if (st < 0 && s.seen_calls == 0) {
            out("code memory: the game runs its own display registration at this launch - frame generation is off this "
                "launch\nm2inj: done\n");
            return 5;
        }
        if (st == 0)
            out("code memory: the first stage's target could not be read back within 1 s (seen_calls %lu)\n",
                (unsigned long)s.seen_calls);
    }
#endif
    /* seen_calls is bumped at the TOP of the hook; the buffer allocation and the combined registration happen
     * afterwards on the game's thread. The first poll can catch it mid-flight (alloc fields still zero, count 0),
     * so wait for the hook to finish before reading the result. */
    for (int i = 0; i < 15000 / POLL_MS; i++) {
        rd(hooked, data, &s, sizeof(s));
        /* done: our buffers were registered, or the combined call ran and failed (expand_count), or the allocation
         * failed and the hook appends none (it clears want_expand before alloc_done) - not a 15 s wait for those */
        if (s.seen_calls > 0 && s.alloc_done && (s.expanded || s.expand_count > 0 || !s.want_expand))
            break;
        if (!proc_alive(hooked))
            break;
        sleep_ms(POLL_MS);
        if (i % (8000 / POLL_MS) == (8000 / POLL_MS) - 1)
            out("...hooked pid %d, waiting for the registration to finish (%ds)\n", hooked, (i + 1) * POLL_MS / 1000);
    }
    rd(hooked, data, &s, sizeof(s));
    out("seen_calls %lu\n", (unsigned long)s.seen_calls);
    if (s.seen_calls == 0) {
        out("the game did not call RegisterBuffers2 within the window (or it registered before we hooked). The hook is\n");
        out("resident; if the game is displaying, it already registered and we lost the race -> need the static approach.\n");
        out("m2inj: done\n");
        return 1;
    }
    out("game call: handle %#lx set %lu start %lu count %lu attr %#lx; game buffers %#lx %#lx\n", (unsigned long)s.last[0],
        (unsigned long)s.last[1], (unsigned long)s.last[2], (unsigned long)s.last[3], (unsigned long)s.last[4],
        (unsigned long)s.game_bufs[0], (unsigned long)s.game_bufs[1]);
    for (unsigned i = 0; i < g_nbuf(); i++)
        out("  our buf[%u] alloc_rc %ld phys %#lx map_rc %ld virt %#lx\n", i, (long)s.alloc_rc[i],
            (unsigned long)s.buf_phys[i], (long)s.map_rc[i], (unsigned long)s.buf_virt[i]);
    out("game record dump (first 96 bytes of its buffer array, as u64):\n");
    for (int i = 0; i < 12; i += 4)
        out("  [%2d] %#018lx %#018lx %#018lx %#018lx\n", i, (unsigned long)s.raw_rec[i],
            (unsigned long)s.raw_rec[i + 1], (unsigned long)s.raw_rec[i + 2], (unsigned long)s.raw_rec[i + 3]);
    out("module region (pre-allocated early, mem_type %lu): virt %#lx bytes %#lx alloc_rc %#lx map_rc %#lx\n",
        (unsigned long)s.mod_mem_type, (unsigned long)s.mod_region, (unsigned long)s.mod_region_bytes,
        (unsigned long)(uint64_t)s.mod_alloc_rc, (unsigned long)(uint64_t)s.mod_map_rc);
    /* sceKernelAvailableDirectMemorySize(start, end, align, &phys, &size): the hooks pass the out
     * pointers in the opposite order, so the names are swapped - avail_size holds where the largest free run
     * starts and avail_phys how long it is (it starts right after our buffers and ends at dms). */
    out("dms probe: dms %#llx (%lld MiB) avail_rc %#lx; largest free run after our buffers: at phys %#llx, %#llx bytes "
        "(%lld MiB)\n",
        (unsigned long long)s.dms, (long long)(s.dms >> 20), (unsigned long)(uint64_t)s.avail_rc,
        (unsigned long long)s.avail_size, (unsigned long long)s.avail_phys, (long long)(s.avail_phys >> 20));
    out("top placement: top_use %#llx; pool at %#llx phys %#llx\n", (unsigned long long)s.top_use,
        (unsigned long long)s.pool_base, (unsigned long long)s.pool_phys);
    out("second-allocator hook: installed %lu got2 %#lx -> hook2 %#lx (fn %#llx, mprotect %#lx)\n",
        (unsigned long)s.h2_installed, (unsigned long)s.got2, (unsigned long)s.hook2_addr,
        (unsigned long long)s.fn_alloc2, (unsigned long)s.fn_mprotect);
    out("device-memory pool (early, type %d): base %#lx bytes %#lx alloc_rc %#lx map_rc %#lx\n", MOD_POOL_TYPE,
        (unsigned long)s.pool_base, (unsigned long)s.pool_bytes, (unsigned long)(uint64_t)s.pool_alloc_rc,
        (unsigned long)(uint64_t)s.pool_map_rc);
    out("combined registration: count %lu, rc %#lx (%ld)%s%s\n", (unsigned long)s.final_count,
        (unsigned long)(uint64_t)s.expand_rc, (long)s.expand_rc, s.fallback ? "  [fell back to the game's own call]" : "",
        s.mirror_rec ? "  [mirror_rec: our record copies the game's]" : "");
    if (s.expanded)
        out("SUCCESS: %lu buffers registered in one call; our %u are at indices %lu..%lu. We can flip them for generated "
            "frames.\n",
            (unsigned long)s.final_count, g_nbuf(), (unsigned long)s.our_start,
            (unsigned long)(s.our_start + g_nbuf() - 1));
    else
        out("combined call refused (game still has its own buffers via fallback). Next: vary our buffer memory type.\n");
    out("m2inj: done\n");
    return 0;
}
