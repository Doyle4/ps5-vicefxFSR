/* gp_now.h - the game patches of the running build (game_build.h): GP_NOW has GP_PATCHES' entries in the same order,
 * GP_NOW[i] is the same patch as GP_PATCHES[i]. An entry with no lines does not exist on the running build. */
#pragma once
#include "game_build.h"
#include "game_patches.h"
#if GB_HAVE_0103
#include "game_patches_0103.h"
_Static_assert(sizeof(GP_PATCHES_0103) == sizeof(GP_PATCHES), "the two tables have the same entries (build_gen.py)");
#endif
static inline const struct gp_patch *gp_now(void) {
#if GB_HAVE_0103
    if (g_gb == GB_0103)
        return GP_PATCHES_0103;
#endif
    return GP_PATCHES;
}
#define GP_NOW gp_now()
