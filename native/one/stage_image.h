/* stage_image.h - VI-Patch step 2: the image the first stage reads into code memory, /data/viceFx/ps5-fg/stage.img
 * (ps5-fsr4-lite THIET-KE-VIPATCH-STEP2.md 2.6). Built by the payload in its own memory when the game process appears
 * (the image base is known then):
 *     +0x0000  the launch hook blob (m2r reghook: reg_entry at 0, hook2 at REG_HOOK2_OFF 0xC80), its placeholder set
 *              to base + 0xe7c6000 (reg_shared), as m2inj.c try_install sets it in the padding
 *     +0x1000  the module loader blob (m3b2 threadblob: the flip hook at 0, the thread entry at 0x400), its
 *              placeholder set to base + 0xe7c7000 (alloc_shared), as m3b3c.c sets it in the padding
 * Between the two: int3 (0xcc), as the blobs' own padding. The image ends with the loader (0x1814 bytes with today's
 * blobs). Both placeholders are patched in the file, so the block is complete once the stage has read it; the sum is
 * the one the stage takes of the bytes it read (the module load's "fnv1a-64", see stg_fnv1a64), so the payload knows
 * it before the game asks.
 *
 * Pure: no process or file access, and no blob header included - the payload passes the bytes (part_m2inj.c and
 * part_m3b3c.c hold the only copies of the blobs), the host test (tests/stage_image_test.c) the committed ones. The
 * placeholders are patched as the two writers do today: the launch hook's at every place it occurs (it holds it twice,
 * reg_entry's and hook2's; m2inj needs at least one), the loader's exactly once (m3b3c refuses any other count). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "game_build.h" /* GB(): the data page of the running game build */

#define STG_IMG_HOOK_OFF 0x0u
#define STG_IMG_LOADER_OFF 0x1000u
#define STG_IMG_MAX 0x2000u
#define STG_IMG_HOOK_DATA 0xe7c6000u   /* eboot-relative: reg_shared (m2inj.c VA_DATA), the launch hook's placeholder */
#define STG_IMG_LOADER_DATA 0xe7c7000u /* eboot-relative: alloc_shared (m3b3c.c VA_DATA), the loader's placeholder */
#define STG_IMG_FILL 0xccu             /* between the two blobs */

struct stg_blob {
    const uint8_t *bytes;
    size_t len;
    uint64_t placeholder; /* REG_PLACEHOLDER for the launch hook, A_PLACEHOLDER for the loader */
};
struct stg_img_info {
    size_t bytes;            /* the image's size: STG_IMG_LOADER_OFF + the loader's length */
    unsigned hook_patched;   /* placeholders patched in the launch hook */
    unsigned loader_patched; /* placeholders patched in the loader (1) */
    uint64_t sum;            /* fnv1a-64 of the image's bytes */
};
enum {
    STG_IMG_OK = 0,
    STG_IMG_E_ARGS,       /* a pointer missing */
    STG_IMG_E_HOOK_LEN,   /* the launch hook is empty or reaches STG_IMG_LOADER_OFF */
    STG_IMG_E_LOADER_LEN, /* the loader is empty or ends past STG_IMG_MAX */
    STG_IMG_E_CAP,        /* the buffer is smaller than the image */
    STG_IMG_E_HOOK_PH,    /* the launch hook does not hold its placeholder */
    STG_IMG_E_LOADER_PH   /* the loader does not hold its placeholder exactly once */
};

/* "fnv1a-64" exactly as the module load sums its image (m3b2 threadblob.c, m3b3c.c) and the stage prototype sums what
 * it read: FNV-1a's prime, but the offset basis written there is 1469598103934665603 (0x14650fb0739d0383), one digit
 * short of the published 14695981039346656037 (0xcbf29ce484222325). Both sides use that value, so the sums agree; it
 * must stay the stage's value (the run script reads it from threadblob.c and m3b3c.c). */
#define STG_FNV_BASIS UINT64_C(1469598103934665603)
#define STG_FNV_PRIME UINT64_C(1099511628211)
static inline uint64_t stg_fnv1a64(const uint8_t *p, size_t n) {
    uint64_t h = STG_FNV_BASIS;
    for (size_t i = 0; i < n; i++) {
        h ^= (uint64_t)p[i];
        h *= STG_FNV_PRIME;
    }
    return h;
}

/* every 8 bytes equal to placeholder (little-endian, as the movabs immediate) set to value, scanned byte by byte as
 * m2inj.c and m3b3c.c do. Returns how many were set */
static inline unsigned stg_patch(uint8_t *p, size_t n, uint64_t placeholder, uint64_t value) {
    unsigned c = 0;
    for (size_t i = 0; i + 8 <= n; i++) {
        uint64_t v;
        memcpy(&v, p + i, 8);
        if (v == placeholder) {
            memcpy(p + i, &value, 8);
            c++;
        }
    }
    return c;
}

/* the image for the game whose eboot is at eboot_base, into out[0, cap). STG_IMG_OK with *info filled; any other
 * value: *info zero, and an image already begun in out cleared to zero (nothing half-patched to write) */
static inline int stg_img_build(uint8_t *out, size_t cap, const struct stg_blob *hook, const struct stg_blob *loader,
                                uint64_t eboot_base, struct stg_img_info *info) {
    if (!out || !hook || !loader || !hook->bytes || !loader->bytes || !info)
        return STG_IMG_E_ARGS;
    memset(info, 0, sizeof(*info));
    if (!hook->len || hook->len > STG_IMG_LOADER_OFF - STG_IMG_HOOK_OFF)
        return STG_IMG_E_HOOK_LEN;
    if (!loader->len || loader->len > STG_IMG_MAX - STG_IMG_LOADER_OFF)
        return STG_IMG_E_LOADER_LEN;
    const size_t bytes = STG_IMG_LOADER_OFF + loader->len;
    if (cap < bytes)
        return STG_IMG_E_CAP;
    memset(out, STG_IMG_FILL, bytes);
    memcpy(out + STG_IMG_HOOK_OFF, hook->bytes, hook->len);
    memcpy(out + STG_IMG_LOADER_OFF, loader->bytes, loader->len);
    const unsigned hp = stg_patch(out + STG_IMG_HOOK_OFF, hook->len, hook->placeholder, eboot_base + GB(STG_IMG_HOOK_DATA));
    const unsigned lp =
        stg_patch(out + STG_IMG_LOADER_OFF, loader->len, loader->placeholder, eboot_base + GB(STG_IMG_LOADER_DATA));
    const int rc = hp < 1 ? STG_IMG_E_HOOK_PH : lp != 1 ? STG_IMG_E_LOADER_PH : STG_IMG_OK;
    if (rc != STG_IMG_OK) {
        memset(out, 0, bytes);
        return rc;
    }
    info->bytes = bytes;
    info->hook_patched = hp;
    info->loader_patched = lp;
    info->sum = stg_fnv1a64(out, bytes);
    return STG_IMG_OK;
}

static inline const char *stg_img_error(int rc) {
    switch (rc) {
    case STG_IMG_OK:
        return "ok";
    case STG_IMG_E_ARGS:
        return "a pointer is missing";
    case STG_IMG_E_HOOK_LEN:
        return "the launch hook does not fit before the module loader";
    case STG_IMG_E_LOADER_LEN:
        return "the module loader does not fit in the image";
    case STG_IMG_E_CAP:
        return "the buffer is smaller than the image";
    case STG_IMG_E_HOOK_PH:
        return "the launch hook does not hold its placeholder";
    case STG_IMG_E_LOADER_PH:
        return "the module loader does not hold its placeholder exactly once";
    default:
        return "unknown error";
    }
}
