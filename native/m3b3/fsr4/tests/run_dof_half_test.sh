#!/bin/bash
# dofhalf 12-19: the DOF quality (Quarter / Half) - the four DOF kernels (D0..D5) on lavapipe, dofedge's (021df13)
# against the ones in the tree: Quarter bit for bit, Half sane, its edge and blur (dof_half_test.cpp has what is
# checked). Needs git, glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
#   bash native/m3b3/fsr4/tests/run_dof_half_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
OLD=021df13 # dofedge-1218: the kernels before the DOF quality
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
# f4_dofz.comp: its colour window steps G texels at Half (dofhalf); Quarter is checked bit for bit by A
"$CXX" -std=c++20 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -Werror -fsanitize=address,undefined \
  -fno-sanitize-recover=all -I "$HERE/.." -o "$B/dof_half_test" "$HERE/dof_half_test.cpp" -lvulkan
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 "$B/dof_half_test" "$B/old" "$B/new"
