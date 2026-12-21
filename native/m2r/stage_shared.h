/* stage_shared.h - shared between the first stage (stage.c, inside the game) and the payload. VI-Patch step 2,
 * THIET-KE-VIPATCH-STEP2.md section 2.
 *
 * The first stage sits in the game's code padding on the sceVideoOutRegisterBuffers2 GOT slot. At the game's first
 * registration it takes a block of direct memory, reads the prepared image (launch hook + module loader) into it with
 * the game's own open / read / close, reports here and waits for the payload's answer. The struct lives in the launch
 * hook's data page (reg_shared at eboot +0xe7c6000) behind VI-Patch's Gyro aim state (0xe7c6b00..0xe7c6c10).
 *
 * Every field but path is one 64-bit word: the payload reads and writes them from outside by offsetof (proc_write.h).
 * Compiles as C and as C++ (no nested struct tags at file scope). */
#pragma once
#include <stdint.h>

#define STAGE_MAGIC UINT64_C(0x6774536d46355350)       /* identifies the struct ("PS5FmStg") */
#define STAGE_PLACEHOLDER UINT64_C(0x5a5a4753425a5a5a) /* movabs immediate in stage.c, patched to the struct's address */

/* Where the struct sits, eboot-relative (PPSA38500). The page from 0xe7c6000 is the launch hook's (reg_shared, its
 * allocation log stops at REG_H2_END 0xb00); 0xe7c6b00..0xe7c6c10 is Gyro aim's; alloc_shared starts at 0xe7c7000. */
#define STAGE_VA_SHARED 0xe7c6c40u
#define STAGE_VA_GYRO_END 0xe7c6c10u /* the end of Gyro aim's state: the struct starts at or after it */
#define STAGE_VA_PAGE_END 0xe7c7000u /* alloc_shared: the struct ends at or before it */

/* The blob's budget, checked by build-stage.sh. 768 keeps the trial launch at step 1's room (design 2.3). */
#define STAGE_MAX 768u

/* The block the stage takes (design section 12, decided): direct memory, 128 KiB (also its alignment), type 12 as the
 * display buffers, mapped read / write / GPU (prot 0x33). The payload makes it executable from outside. */
#define STAGE_REGION_BYTES UINT64_C(0x20000)
#define STAGE_MEM_TYPE 12u
#define STAGE_MAP_PROT 0x33
/* search_end when the payload cannot read sceKernelGetDirectMemorySize() (the launch hook's own fallback) */
#define STAGE_SEARCH_END_FALLBACK INT64_C(0x380000000)
/* how long a call waits for the answer before it goes to the game's own function (1 ms sleeps) */
#define STAGE_WAIT_MS 5000u

/* skip_load (below): what the stage does on its first call before it asks. VI-Patch step 2 fix (a) adds MAP, which
 * takes the game's open / read / close off the game's thread - the stage only allocates and maps the block, and the
 * payload writes the image into it from outside (cm_wr) and checks it by reading back. */
#define STAGE_LOAD_FULL 0u /* allocate, map, and read the image with the game's own open / read / close */
#define STAGE_LOAD_NONE 1u /* do nothing: no allocate, no map, no read - only ask (a test switch) */
#define STAGE_LOAD_MAP 2u  /* allocate and map only; the payload writes the image into the block from outside (fix a) */

/* The image: written by the payload, read by the stage into the block. */
#define STAGE_IMAGE_PATH "/data/viceFx/ps5-fg/stage.img"
#define STAGE_PATH_BYTES 48u
#define STG_HOOK_OFF 0x0u      /* the launch hook blob (reg_entry at 0, hook2 at REG_HOOK2_OFF) */
#define STG_LOADER_OFF 0x1000u /* the module loader blob (the flip hook at 0, the thread entry at 0x400) */
#define STG_IMAGE_MAX 0x2000u  /* the image's size limit */
/* the stage's sum over the bytes it read: fnv1a-64, as the module load's */
#define STAGE_FNV_BASIS UINT64_C(1469598103934665603)
#define STAGE_FNV_PRIME UINT64_C(1099511628211)

/* state */
#define STAGE_ST_IDLE 0u    /* not called yet */
#define STAGE_ST_LOADING 1u /* a caller won the claim (lock cmpxchg 0 -> 1) and is mapping and reading */
#define STAGE_ST_ASKED 2u   /* the results below are final: the question to the payload */

/* The handshake:
 *   state   the stage only: 0 -> 1 by the caller that loads, 1 -> 2 when the results are written.
 *   answer  the payload only, once, after state is 2: where every call continues. One of: base (the launch hook in the
 *           block, after the block was made executable and reg_shared.hook2_addr written), the launch hook's place in
 *           the code padding (the fallback), or orig (the game's own function: no frame generation at this launch).
 *           0 = no answer yet. The stage never jumps anywhere the payload did not name, other than orig.
 *   target  the stage only (lock cmpxchg 0 -> t): the answer, or orig when wait_ms passed with no answer. Once set it
 *           never changes, so a late answer changes nothing. The payload reads it back: equal to its answer = in use;
 *           anything else = the stage timed out and the game runs its own function. */
struct stage_shared {
    uint64_t magic; /* 0x00 STAGE_MAGIC */
    /* written by the payload before the GOT slot points at the stage */
    uint64_t orig;         /* 0x08 the game's own sceVideoOutRegisterBuffers2 */
    uint64_t fn_alloc;     /* 0x10 sceKernelAllocateDirectMemory */
    uint64_t fn_map;       /* 0x18 sceKernelMapDirectMemory */
    uint64_t fn_open;      /* 0x20 open */
    uint64_t fn_read;      /* 0x28 read */
    uint64_t fn_close;     /* 0x30 close */
    uint64_t fn_usleep;    /* 0x38 sceKernelUsleep */
    uint64_t region_bytes; /* 0x40 the block's size and alignment (STAGE_REGION_BYTES) */
    uint64_t image_bytes;  /* 0x48 the file's size; the stage never reads more than region_bytes */
    int64_t search_end;    /* 0x50 the game's sceKernelGetDirectMemorySize(), or STAGE_SEARCH_END_FALLBACK */
    uint64_t mem_type;     /* 0x58 STAGE_MEM_TYPE */
    uint64_t wait_ms;      /* 0x60 STAGE_WAIT_MS */
    uint64_t skip_load;    /* 0x68 STAGE_LOAD_* : FULL (0) read the image; NONE (1) do nothing; MAP (2) map only */
    /* the handshake (above) */
    uint64_t state;  /* 0x70 STAGE_ST_* */
    uint64_t answer; /* 0x78 the payload: where calls continue (0 = no answer yet) */
    uint64_t target; /* 0x80 the stage: where every call goes from now on (0 = not decided) */
    /* written by the stage */
    uint64_t calls;              /* 0x88 calls that found target still 0 */
    int64_t alloc_rc;            /* 0x90 sceKernelAllocateDirectMemory */
    int64_t map_rc;              /* 0x98 sceKernelMapDirectMemory */
    int64_t open_rc;             /* 0xa0 the file descriptor, or < 0 */
    uint64_t phys;               /* 0xa8 the block's physical address */
    uint64_t base;               /* 0xb0 the block's address in the game (0 = not mapped) */
    uint64_t got;                /* 0xb8 bytes read */
    uint64_t sum;                /* 0xc0 fnv1a-64 of those bytes */
    char path[STAGE_PATH_BYTES]; /* 0xc8 STAGE_IMAGE_PATH, written by the payload */
    /* fix (b): pass the first pass_calls registrations straight to the game's own function (counted in calls) before the
     * stage loads and asks. 0 = ask on the first call (as before). It takes over at a later registration so the game's
     * display thread is never held during boot; the launch hook does not need the first registration (reghook.c). */
    uint64_t pass_calls; /* 0xf8 the count of first calls to pass through before asking (fix b) */
};

#ifdef __cplusplus
#define STAGE_STATIC_ASSERT(c, m) static_assert(c, m)
#else
#define STAGE_STATIC_ASSERT(c, m) _Static_assert(c, m)
#endif
STAGE_STATIC_ASSERT(sizeof(struct stage_shared) == 256u && __builtin_offsetof(struct stage_shared, path) == 0xc8u &&
                        __builtin_offsetof(struct stage_shared, pass_calls) == 0xf8u,
                    "stage_shared: 25 words, path[48], then pass_calls, 256 bytes");
STAGE_STATIC_ASSERT(STAGE_VA_SHARED >= STAGE_VA_GYRO_END && STAGE_VA_SHARED % 64u == 0u,
                    "stage_shared starts after Gyro aim's state, on its own cache line");
STAGE_STATIC_ASSERT(STAGE_VA_SHARED + sizeof(struct stage_shared) <= STAGE_VA_PAGE_END,
                    "stage_shared ends before alloc_shared (eboot 0xe7c7000)");
STAGE_STATIC_ASSERT(sizeof(STAGE_IMAGE_PATH) <= STAGE_PATH_BYTES, "the image path fits in path[]");
STAGE_STATIC_ASSERT(STG_LOADER_OFF < STG_IMAGE_MAX && STG_IMAGE_MAX <= STAGE_REGION_BYTES,
                    "the image fits in the block");

/* The fields m2inj's try_install hands the payload's M2INJ_STAGE seam (native/one codemem.inc) when code memory may be
 * used at this launch: the game's own sceVideoOutRegisterBuffers2 and the game libkernel symbols the first stage needs,
 * all resolved by m2inj. The payload writes the image file and stage_shared with these, and returns the stage's place in
 * the code padding (one_cave_stage), or 0 = step 1. Here so both sides (m2inj.c and codemem.inc) see the same layout. */
struct m2inj_stage_in {
    uint64_t orig;      /* the game's own sceVideoOutRegisterBuffers2 (the GOT slot's current value) */
    uint64_t fn_alloc;  /* sceKernelAllocateDirectMemory */
    uint64_t fn_map;    /* sceKernelMapDirectMemory */
    uint64_t fn_open;   /* open */
    uint64_t fn_read;   /* read */
    uint64_t fn_close;  /* close */
    uint64_t fn_usleep; /* sceKernelUsleep */
};
