#!/bin/bash
# sources.sh - the vkd3d-shader subset dxbc2spv builds (third_party/vkd3d-shader, vkd3d 1.19, LGPL-2.1+): sourced by
# native/one/build.sh (the PS5 loader) and run_host_test.sh. Sets D2S_SRCS and D2S_CFLAGS.
D2S_HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
D2S_VK="$D2S_HERE/../../third_party/vkd3d-shader"
D2S_SRCS=(
  "$D2S_HERE/dxbc2spv.c" "$D2S_HERE/dxbc2spv_stubs.c"
  "$D2S_VK/libs/vkd3d-shader/vkd3d_shader_main.c" "$D2S_VK/libs/vkd3d-shader/dxbc.c" "$D2S_VK/libs/vkd3d-shader/tpf.c"
  "$D2S_VK/libs/vkd3d-shader/ir.c" "$D2S_VK/libs/vkd3d-shader/spirv.c" "$D2S_VK/libs/vkd3d-shader/checksum.c"
  "$D2S_VK/libs/vkd3d-shader/d3d_asm.c"
  "$D2S_VK/libs/vkd3d-common/debug.c" "$D2S_VK/libs/vkd3d-common/error.c"
  "$D2S_VK/libs/vkd3d-common/memory.c" "$D2S_VK/libs/vkd3d-common/utf8.c"
)
D2S_CFLAGS="-I$D2S_HERE -I$D2S_VK/include -I$D2S_VK/include/private -I$D2S_VK/libs/vkd3d-shader -DLIBVKD3D_SHADER_SOURCE \
-DHAVE_CONFIG_H -DVKD3D_NO_TRACE_MESSAGES -DVKD3D_NO_DEBUG_MESSAGES -Wno-error"
