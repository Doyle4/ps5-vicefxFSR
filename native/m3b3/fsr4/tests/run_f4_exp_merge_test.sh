#!/bin/bash
# fx-crash 12-18: f4_exp.comp's histogram merge (invocation t sums bin column t into shared cb[]; up to 608fb3e
# invocation 0 alone filled a private c[64]) against the old kernel, bit for bit, on lavapipe over a run of frames
# (f4_exp_merge_test.cpp); also vkCreateComputePipelines' time for cine1's kernel (4b3de6b), the old and the new one.
# Needs git, glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
OLD=608fb3e   # the last commit with invocation 0's merge
CINE1=4b3de6b # cine1's kernel (before fix 1): timed only
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
git -C "$HERE" show "$OLD:native/m3b3/fsr4/f4_exp.comp" > "$B/old.comp"
git -C "$HERE" show "$CINE1:native/m3b3/fsr4/f4_exp.comp" > "$B/cine1.comp"
glslangValidator -V --target-env vulkan1.1 -o "$B/new.spv" "$HERE/../f4_exp.comp" > /dev/null
glslangValidator -V --target-env vulkan1.1 -o "$B/old.spv" "$B/old.comp" > /dev/null
glslangValidator -V --target-env vulkan1.1 -o "$B/cine1.spv" "$B/cine1.comp" > /dev/null
for k in new old cine1; do spirv-val --target-env vulkan1.1 "$B/$k.spv"; done
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -o "$B/f4_exp_merge_test" "$HERE/f4_exp_merge_test.cpp" -lvulkan
# no shader cache: every vkCreateComputePipelines compiles
MESA_SHADER_CACHE_DISABLE=true VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 \
  "$B/f4_exp_merge_test" "$B/old.spv" "$B/new.spv" "$B/cine1.spv"
