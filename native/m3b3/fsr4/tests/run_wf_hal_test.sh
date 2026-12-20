#!/bin/bash
# WindyFilm step 5b: halation and bloom - f4_hal.comp's passes (as the console compiles it) and the composite's read
# (wf_hal.glsl, through wf_hal_test.comp; 5e: Lab's through wf_lab_test.comp; Halation Wrap's through wf_wrap_test.comp)
# on lavapipe against wf_hal.h's CPU mirror (wf_hal_test.cpp).
# Needs glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
glslangValidator -V --target-env vulkan1.1 -o "$B/g.spv" "$HERE/../f4_hal.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/g.spv"
glslangValidator -V --target-env vulkan1.1 -o "$B/a.spv" "$HERE/wf_hal_test.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/a.spv"
glslangValidator -V --target-env vulkan1.1 -o "$B/l.spv" "$HERE/wf_lab_test.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/l.spv"
glslangValidator -V --target-env vulkan1.1 -o "$B/w.spv" "$HERE/wf_wrap_test.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/w.spv"
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -o "$B/wf_hal_test" "$HERE/wf_hal_test.cpp" -lvulkan
# flareskip (perf 12-20): and f4_hal.comp of 451d3da (before flareskip: an exp() a tap, every copy summed) beside it.
# Where git cannot reach the commit from here (a worktree made on another system), WF_HAL_PRE_DIR may name a directory
# holding that commit's native/m3b3/fsr4/f4_hal.comp and *.glsl
before() { # f4_hal.comp and its includes of 451d3da into $B/pre, compiled
  mkdir -p "$B/pre"
  if [ -n "${WF_HAL_PRE_DIR:-}" ]; then cp "$WF_HAL_PRE_DIR"/f4_hal.comp "$WF_HAL_PRE_DIR"/*.glsl "$B/pre/" 2>/dev/null || return 1
  else for f in f4_hal.comp $(git -C "$HERE" ls-tree --name-only 451d3da -- ../ 2>/dev/null | grep -E '\.glsl$'); do
         git -C "$HERE" show "451d3da:native/m3b3/fsr4/$(basename "$f")" > "$B/pre/$(basename "$f")" 2>/dev/null || return 1; done
  fi
  [ -s "$B/pre/f4_hal.comp" ] && glslangValidator -V --target-env vulkan1.1 -o "$B/pre.spv" "$B/pre/f4_hal.comp" > /dev/null
}
PRE=""
if before; then PRE="$B/pre.spv"
else echo "NOTE: f4_hal.comp before flareskip (451d3da) is not reachable from here: its comparison is skipped"; fi
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 "$B/wf_hal_test" "$B/g.spv" "$B/a.spv" "$B/l.spv" "$B/w.spv" "$PRE"
