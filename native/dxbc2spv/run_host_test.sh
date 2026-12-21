#!/bin/bash
# run_host_test.sh <dir> [<Lossless.dll 3.3> [<Lossless.dll 3.2.2>]] - build dxbc2spv on the host (gcc, Linux/WSL with
# the Vulkan headers) and check it:
#  1. d2s_test: <dir>/dxbc/N.dxbc (Lossless Scaling 3.3's shaders 255, 256, 280..302) against <dir>/new/N.rb.spv;
#  2. cache_test: the loader's cache (lsfg_cache.c) written to /tmp, then read by lossless_dll.cpp as the module does.
# The DLLs and shaders are the player's own; never in the repo.
set -euo pipefail
. "$(dirname "${BASH_SOURCE[0]}")/sources.sh"
O=/tmp/dxbc2spv-host; mkdir -p $O/vma $O/root
for f in "${D2S_SRCS[@]}" "$D2S_HERE/lsfg_cache.c"; do gcc -O1 -c $D2S_CFLAGS -DLSFG_VFX_ROOT="\"$O/root\"" "$f" -o "$O/$(basename "$f" .c).o"; done
if [ -d "${1:-}/dxbc" ]; then
  gcc -O1 $D2S_CFLAGS -o $O/d2s_test "$D2S_HERE/d2s_test.c" $(ls $O/*.o | grep -v lsfg_cache) -lm -lpthread
  $O/d2s_test "$1"
fi
if [ -n "${2:-}" ]; then
  # lossless_dll.cpp needs only the names of lsfg_vk.h's VMA types, not VMA itself
  printf '#pragma once\ntypedef struct VmaAllocator_T *VmaAllocator;\ntypedef struct VmaAllocation_T *VmaAllocation;\n' > $O/vma/vk_mem_alloc.h
  L="$D2S_HERE/../../third_party/lsfg-vk"
  g++ -std=c++20 -O1 -I$O/vma -I"$L" -I"$D2S_HERE" -DLSFG_VFX_ROOT="\"$O/root\"" \
    -DLSFG_SPIRV_CACHE="\"$O/root/ps5-lsfg/lsfg-spirv.bin\"" -o $O/cache_test "$D2S_HERE/cache_test.cpp" \
    "$L/lossless_dll.cpp" "$L/lsfg_translate.cpp" $O/*.o -lm -lpthread
  rm -rf $O/root/ps5-lsfg
  $O/cache_test "$2" ${3:+"$3"}
fi
