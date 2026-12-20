#!/bin/bash
# WindyFilm step 5a: the grain's template (f4_grain.comp, as the console compiles it) and composite (wf_grain.glsl,
# through wf_grain_test.comp) on lavapipe against wf_grain.h's CPU mirror (wf_grain_test.cpp).
# Needs glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
glslangValidator -V --target-env vulkan1.1 -o "$B/g.spv" "$HERE/../f4_grain.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/g.spv"
glslangValidator -V --target-env vulkan1.1 -o "$B/a.spv" "$HERE/wf_grain_test.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/a.spv"
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -o "$B/wf_grain_test" "$HERE/wf_grain_test.cpp" -lvulkan
# labbake (THIET-KE-LABBAKE-1219.md 5.1): the same test kernel over the shaders of 09d6e16 (before labbake): Lab's
# grain against it within the stated tolerance
# labtile (perf 12-20): and over the shaders of 8d2cfdb (before labtile): every grain that is not a baked Lab, bit for bit.
# Where git cannot reach a commit from here (a worktree made on another system), WF_GRAIN_OLD_DIR / WF_GRAIN_PRE_DIR may
# name a directory holding that commit's native/m3b3/fsr4/*.glsl
before() { # commit, name, a directory with its .glsl or ""
  mkdir -p "$B/$2/tests"
  if [ -n "$3" ]; then cp "$3"/*.glsl "$B/$2/" 2>/dev/null || true
  else for f in $(git -C "$HERE" ls-tree --name-only "$1" -- ../ 2>/dev/null | grep -E '\.glsl$'); do
         git -C "$HERE" show "$1:native/m3b3/fsr4/$(basename "$f")" > "$B/$2/$(basename "$f")" || return 1; done
  fi
  [ -s "$B/$2/wf_grain.glsl" ] && cp "$HERE/wf_grain_test.comp" "$B/$2/tests/" &&
    glslangValidator -V --target-env vulkan1.1 -o "$B/$2.spv" "$B/$2/tests/wf_grain_test.comp" > /dev/null
}
OLDA="" PREA=""
if before 09d6e16 old "${WF_GRAIN_OLD_DIR:-}"; then OLDA="$B/old.spv"
else echo "NOTE: the shaders before labbake (09d6e16) are not reachable from here: Lab's comparison is skipped"; fi
if before 8d2cfdb pre "${WF_GRAIN_PRE_DIR:-}"; then PREA="$B/pre.spv"
else echo "NOTE: the shaders before labtile (8d2cfdb) are not reachable from here: the unbaked grains' comparison is skipped"; fi
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 "$B/wf_grain_test" "$B/g.spv" "$B/a.spv" "$OLDA" "$PREA"
