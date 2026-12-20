#!/bin/bash
# Lens Step A (the lighting handoff 1217, section 3): wl_lens.h on the CPU and f4_rcas.comp itself on lavapipe
# (wl_lens_test.cpp), with made-up lens files and tables only.
#   bash native/m3b3/fsr4/tests/run_wl_lens_test.sh                  # made-up data only (no lens data)
#   WL_DIR=<dir> bash native/m3b3/fsr4/tests/run_wl_lens_test.sh     # + the owner's windylens.wld where it is:
#       test_wl_glass.cpp's checksum, and the one-lens read against the whole file for every lens at five settings
# The lens file is private: never copied into the repo; the test reads it where it is.
# Needs glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
F4="$HERE/.."
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
# the console's kernel, as build-f1-wsl.sh compiles it, and wl_glass.glsl whole
glslangValidator -V --target-env vulkan1.1 -o "$B/rcas.spv" "$F4/f4_rcas.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/rcas.spv"
glslangValidator -V --target-env vulkan1.1 -I"$F4" -o "$B/glass.spv" "$HERE/check_wl_glass.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/glass.spv"
FLAGS=(-std=c++20 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -Werror -fsanitize=address,undefined -fno-sanitize-recover=all)
"$CXX" "${FLAGS[@]}" -o "$B/wl_lens_test" "$HERE/wl_lens_test.cpp" -lvulkan
D=${WL_DIR:-}
if [ -n "$D" ]; then
  "$CXX" -std=c++20 -O2 -Wall -Wextra -I"$F4" -o "$B/test_wl_glass" "$HERE/test_wl_glass.cpp"
  "$B/test_wl_glass" "$D/windylens.wld"
fi
# LENSFX: the kernel before it (cfg-1217's base, 903a31f) - with the eight floats 0 the new one must give its output
OLD=""
if git -C "$HERE" show 903a31f:native/m3b3/fsr4/f4_rcas.comp > "$B/old.comp" 2>/dev/null &&
   glslangValidator -V --target-env vulkan1.1 -I"$F4" -o "$B/old.spv" "$B/old.comp" > /dev/null; then
  OLD="$B/old.spv"
else
  echo "NOTE: the kernel before LENSFX (903a31f) is not reachable from here: its comparison is skipped"
fi
# G1 (THIET-KE-FILMOFF-1218.md 5): the kernel before the film-OFF effects (filmoff-1218 step 1, 2cfb11a) - every film
# ON case and the film OFF with no effect must give its output bit for bit
FOLD=""
if git -C "$HERE" show 2cfb11a:native/m3b3/fsr4/f4_rcas.comp > "$B/fold.comp" 2>/dev/null &&
   glslangValidator -V --target-env vulkan1.1 -I"$F4" -o "$B/fold.spv" "$B/fold.comp" > /dev/null; then
  FOLD="$B/fold.spv"
else
  echo "NOTE: the kernel before the film-OFF effects (2cfb11a) is not reachable from here: its comparison is skipped"
fi
# labbake (THIET-KE-LABBAKE-1219.md 5.1): the kernel before it (09d6e16) - Lab's grain within the stated tolerance
LOLD=""
mkdir -p "$B/lold"
if for f in $(git -C "$HERE" ls-tree --name-only 09d6e16 -- ../ 2>/dev/null | grep -E '\.(glsl|comp)$'); do
     git -C "$HERE" show "09d6e16:native/m3b3/fsr4/$(basename "$f")" > "$B/lold/$(basename "$f")" || exit 1; done &&
   [ -s "$B/lold/f4_rcas.comp" ] &&
   glslangValidator -V --target-env vulkan1.1 -o "$B/lold.spv" "$B/lold/f4_rcas.comp" > /dev/null; then
  LOLD="$B/lold.spv"
else
  echo "NOTE: the kernel before labbake (09d6e16) is not reachable from here: Lab's comparison is skipped"
fi
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 WL_OLD_SPV="$OLD" WF_FILMOFF_OLD_SPV="$FOLD" WF_LAB_OLD_SPV="$LOLD" \
  "$B/wl_lens_test" "$B/rcas.spv" "$D"
