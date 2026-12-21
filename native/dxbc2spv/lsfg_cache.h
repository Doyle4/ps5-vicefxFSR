/* lsfg_cache.h - the LSFG SPIR-V cache for a Lossless.dll without SPIR-V (Lossless Scaling 3.3.0.0): see lsfg_cache.c */
#ifndef LSFG_CACHE_H
#define LSFG_CACHE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#ifndef LSFG_VFX_ROOT
#define LSFG_VFX_ROOT "/data/viceFx" /* ViceFX's own folder (host tests point it elsewhere) */
#endif
#define LSFG_VFX_FOLDER LSFG_VFX_ROOT "/ps5-lsfg" /* the cache; the DLL may sit here too */
#define LSFG_OLD_FOLDER "/data/ps5-lsfg"        /* where 1.0.0 looked for the DLL (still read) */
#define LSFG_CACHE_PATH LSFG_VFX_FOLDER "/lsfg-spirv.bin"

/* The file: a header, then per shader {id, size, size bytes of SPIR-V (a multiple of 4)}. The ids are the chain's
 * (lossless_dll.h PerformanceShaderIds: 255, 256, 280..302); the DLL's size and FNV-1a 64 tie it to one DLL. */
#define LSFG_CACHE_MAGIC 0x53333346u /* "F33S" */
#define LSFG_CACHE_VERSION 1u
struct lsfg_cache_header
{
    uint32_t magic, version;
    uint64_t dll_size, dll_fnv;
    uint32_t count, reserved;
};

uint64_t lsfg_fnv1a64(const void *data, size_t size);

/* The player's Lossless.dll: LSFG_VFX_FOLDER first, then LSFG_OLD_FOLDER, any case of the name (as lossless_dll.cpp's
 * FindLosslessDllAny); 0 and `out` = LSFG_VFX_FOLDER/Lossless.dll when neither has one. */
int lsfg_find_dll(char *out, size_t out_size);

/* Run by the loader before the launch: when `dll_path` holds no SPIR-V (no resource 304) but has the DXBC shaders,
 * translates them (dxbc2spv) into LSFG_CACHE_PATH, unless a cache for this very DLL is there already. Returns 0 nothing
 * to do (no DLL, or one with SPIR-V), 1 the cache is there for it, 2 written now, < 0 failed; `msg` says what. */
int lsfg_cache_prepare(const char *dll_path, char *msg, size_t msg_size);

#ifdef __cplusplus
}
#endif
#endif
