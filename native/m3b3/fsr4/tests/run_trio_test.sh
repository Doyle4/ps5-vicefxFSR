#!/bin/bash
# trioplan 12-19 (notes-2/trioplan/FABLE-TRIOPLAN-DESIGN.md 6): a modelled soap-bubble map (Meyer Trioplan) packed by the
# light rule, with the four DOF kernels (D0..D5) on lavapipe - the rim against the PC's preset branch, the energy, the
# measured rule's loss, the chroma trim, the PC's own pipeline, the jitter (trio_test.cpp has what is checked). The map is
# made in the test; no lens data. The rim's numbers are the notes' (private): TRIO_NOTES=<dir> reads <dir>/rim.txt
# ("pc=outer,width,inner,at,width" and "tuned=..." lines) and, when there, checks <dir>/out/extra.wld (the private tool's,
# read where it is: lens 145 is its record 1, a light round map of the tuned set's bytes); without it a made-up ring.
# A1: D1, D3 and D5's SPIR-V is dofmap 2's (4b97949), byte for byte; the gather's changed in trioplan 5 only (a round map
# skips the turn): 4b97949's is the one before it, passed to trio_test for A2 (bit for bit with word 10 clear).
# Needs git, glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
#   bash native/m3b3/fsr4/tests/run_trio_test.sh
#   TRIO_NOTES=/mnt/d/PS5mod/ViceFX/notes-2/trioplan bash native/m3b3/fsr4/tests/run_trio_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
BASE=4b97949 # dofmap-1218 step 2: the kernels the trioplan steps 1-4 keep
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
mkdir -p "$B/base" "$B/basesrc" "$B/new"
TOP=$(git -C "$HERE" rev-parse --show-toplevel)
git -C "$TOP" archive "$BASE:native/m3b3/fsr4" | tar -x -C "$B/basesrc"
for k in dofa dofp dofg dofz; do
    glslangValidator -V --target-env vulkan1.1 -o "$B/base/$k.spv" "$B/basesrc/f4_$k.comp" > /dev/null
    glslangValidator -V --target-env vulkan1.1 -o "$B/new/$k.spv" "$HERE/../f4_$k.comp" > /dev/null
    spirv-val --target-env vulkan1.1 "$B/base/$k.spv"
    spirv-val --target-env vulkan1.1 "$B/new/$k.spv"
done
for k in dofa dofp dofz; do
    if cmp -s "$B/base/$k.spv" "$B/new/$k.spv"; then echo "A1 f4_$k: SPIR-V byte-identical to $BASE's"
    else echo "FAIL A1 f4_$k: SPIR-V differs from $BASE's"; exit 1; fi
done
RIM=""; TUNED=""; XFILE=""
if [ -n "${TRIO_NOTES:-}" ]; then
    [ -f "$TRIO_NOTES/rim.txt" ] || { echo "FAIL TRIO_NOTES: no rim.txt in $TRIO_NOTES" >&2; exit 1; }
    RIM=$(sed -n 's/^pc=\([-0-9.,]*\).*/\1/p' "$TRIO_NOTES/rim.txt" | head -1)
    TUNED=$(sed -n 's/^tuned=\([-0-9.,]*\).*/\1/p' "$TRIO_NOTES/rim.txt" | head -1)
    [ -f "$TRIO_NOTES/out/extra.wld" ] && XFILE="$TRIO_NOTES/out/extra.wld" # the tool's file, read where it is
fi
"$CXX" -std=c++20 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -Werror -fsanitize=address,undefined \
  -fno-sanitize-recover=all -I "$HERE/.." -o "$B/trio_test" "$HERE/trio_test.cpp" -lvulkan
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 TRIO_RIM="$RIM" TRIO_TUNED="$TUNED" TRIO_XFILE="$XFILE" "$B/trio_test" "$B/new" "$B/base"
