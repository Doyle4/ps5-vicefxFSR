#!/bin/bash
# dofmap 12-19: the lens's measured bokeh in the gather (D4) - the four DOF kernels (D0..D5) on lavapipe, dofhalf's
# (48739e6) against the ones in the tree: no map bit for bit, the map's shape and light against the PC's formula, Half,
# the halves, the stop (dof_map_test.cpp has what is checked). The maps are made in the test; no lens data.
# Needs git, glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
#   bash native/m3b3/fsr4/tests/run_dof_map_test.sh
#   WL_DIR=<dir> bash native/m3b3/fsr4/tests/run_dof_map_test.sh <lens> ...   # + those lenses of the owner's file
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
OLD=48739e6 # dofhalf-1218: the kernels before the map
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
mkdir -p "$B/old" "$B/oldsrc" "$B/new"
TOP=$(git -C "$HERE" rev-parse --show-toplevel) # git archive from a subfolder keeps only that subfolder
git -C "$TOP" archive "$OLD:native/m3b3/fsr4" | tar -x -C "$B/oldsrc"
for k in dofa dofp dofg dofz; do
    glslangValidator -V --target-env vulkan1.1 -o "$B/old/$k.spv" "$B/oldsrc/f4_$k.comp" > /dev/null
    glslangValidator -V --target-env vulkan1.1 -o "$B/new/$k.spv" "$HERE/../f4_$k.comp" > /dev/null
    spirv-val --target-env vulkan1.1 "$B/old/$k.spv"
    spirv-val --target-env vulkan1.1 "$B/new/$k.spv"
done
# only a #define of wd_dof.glsl reaches D1, D3 and D5: their SPIR-V is the one before, byte for byte
for k in dofa dofp dofz; do
    if cmp -s "$B/old/$k.spv" "$B/new/$k.spv"; then echo "f4_$k: SPIR-V byte-identical to $OLD's"
    else echo "FAIL f4_$k: SPIR-V differs from $OLD's"; exit 1; fi
done
# the flag and the map's sizes: wd_dof.glsl as wd_dof.h / wl_lens.h (static_asserts hold those two together)
for d in "WD_F_MAP 16u" "WM_HEAD 16u" "WM_HALF_WORDS 16400u"; do
    grep -q "^#define $d" "$HERE/../wd_dof.glsl" || { echo "FAIL wd_dof.glsl: no '#define $d'"; exit 1; }
done
echo "wd_dof.glsl: WD_F_MAP 16u, WM_HEAD 16u, WM_HALF_WORDS 16400u (as wd_dof.h, wl_lens.h)"
"$CXX" -std=c++20 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -Werror -fsanitize=address,undefined \
  -fno-sanitize-recover=all -I "$HERE/.." -o "$B/dof_map_test" "$HERE/dof_map_test.cpp" -lvulkan
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 WL_DIR="${WL_DIR:-}" "$B/dof_map_test" "$B/old" "$B/new" "$@"
