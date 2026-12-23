/* heap_pool.h - issue #12 (21 Dec, PS5 Pro 13.60, ViceFX 1.0.0): the module heap's memory on a console with the
 * driver's device-memory pool (a Pro; m3b3c.c gives a base PS5 none).
 *
 * On that Pro the kernel had 94 MiB of direct memory free at module start (the base PS5: 580 MiB), because the launch
 * hook's 1 GiB pool is mapped late from it. lsfg_heap_probe took one 64 MiB kernel chunk (30 MiB left), the 80 MiB
 * compile arena found no room (ps5-heap.txt: "malloc 83886080 bytes: no room in the chunks -> the system heap: NULL"),
 * the uimask capture's 24 MiB took the compiler stack's freed block, and the next pipeline compile (FSR3's SW HDR resolve,
 * any FSR4 chain) found neither a stack block nor 64 MiB of kernel: it ran on the calling thread's own stack, its small
 * blocks spilled into the game's full heap, and the game closed.
 *
 * Now: when the pool is a Pro's (978 MiB handed to the module), the pool's last HEAP_PRO_SLICE bytes become the heap's
 * first chunk, before lsfg_heap_probe - the probe then takes nothing from the kernel. 224 MiB = the 32 MiB thread-test
 * block + the 80 MiB arena + the compiler's 32 MiB stack + 80 MiB for requests outside a compile (the 24 MiB capture,
 * the 26 MiB one a base PS5 logs, both at once, and the arena's extensions). The driver keeps the rest of the pool
 * (754 MiB; FSR4 with its 4K pairs + MOTION's pool take 464 of it). */
#pragma once
#include <stdint.h>

#define HEAP_PRO_SLICE (224ull << 20)
#define HEAP_PRO_MIN_POOL (768ull << 20) /* a Pro's pool is 978 MiB here; m3b3c.c gives a base PS5 none */

/* the bytes of the pool the heap gets first (0: none - no pool, or one too small to spare them) */
static inline uint64_t m3_heap_pool_slice(uint64_t pool_bytes)
{
    return pool_bytes >= HEAP_PRO_MIN_POOL ? HEAP_PRO_SLICE : 0;
}
