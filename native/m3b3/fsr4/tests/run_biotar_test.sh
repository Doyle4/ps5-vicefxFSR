#!/bin/bash
# biotar 12-19 (notes-2/biotar/FABLE-BIOTAR-DESIGN.md 6): the Biotar's swirl as a thin measured-rule bokeh map, with the
# four DOF kernels (D0..D5) on lavapipe - the shape against dofmap's reference and the PC's preset branch, the energy,
# the stop, the jitter (biotar_test.cpp has what is checked). The map is made in the test; no lens data. The lens's
# numbers are the notes' (private): BIO_NOTES=<dir> reads <dir>/nums.txt ("corner=a" and "pc=focal,f,petzval,falloff,
# box,box radius,outer,outer width,barrel radius,barrel length" lines) and, when there, checks <dir>/out/extra.wld (the
# private tool's, read where it is: lens 146 its record 2) against <dir>/../trioplan/out/extra.wld; without it made-up
# numbers. With WL_DIR (the owner's windylens.wld where it is) and BIO_LENS (the source record's number) too: T2, the
# middle lamp of lens 146 against its source record, printed.
# Default identical: nothing outside tests/ differs from 6f78153 (trioplan 5), and the four DOF kernels' SPIR-V is its
# own, byte for byte.
# Needs git, glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe).
#   bash native/m3b3/fsr4/tests/run_biotar_test.sh
#   BIO_NOTES=/mnt/d/PS5mod/ViceFX/notes-2/biotar [WL_DIR=<dir> BIO_LENS=<n>] bash native/m3b3/fsr4/tests/run_biotar_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
BASE=6f78153 # trioplan 5: the kernels and the code the Biotar leaves as they are
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
mkdir -p "$B/base" "$B/basesrc" "$B/new"
TOP=$(git -C "$HERE" rev-parse --show-toplevel)
OUT=$(git -C "$TOP" diff --name-only "$BASE" -- native/m3b3 | grep -v '/tests/' || true)
if [ -n "$OUT" ]; then echo "FAIL default identical: files outside tests/ differ from $BASE's:"; echo "$OUT"; exit 1; fi
echo "default identical: no file of native/m3b3 outside tests/ differs from $BASE's"
git -C "$TOP" archive "$BASE:native/m3b3/fsr4" | tar -x -C "$B/basesrc"
for k in dofa dofp dofg dofz; do
    glslangValidator -V --target-env vulkan1.1 -o "$B/base/$k.spv" "$B/basesrc/f4_$k.comp" > /dev/null
    glslangValidator -V --target-env vulkan1.1 -o "$B/new/$k.spv" "$HERE/../f4_$k.comp" > /dev/null
    spirv-val --target-env vulkan1.1 "$B/new/$k.spv"
    if cmp -s "$B/base/$k.spv" "$B/new/$k.spv"; then echo "f4_$k: SPIR-V byte-identical to $BASE's"
    else echo "FAIL f4_$k: SPIR-V differs from $BASE's"; exit 1; fi
done
NUMS=""; XFILE=""; TFILE=""; WLD=""
if [ -n "${BIO_NOTES:-}" ]; then
    [ -f "$BIO_NOTES/nums.txt" ] || { echo "FAIL BIO_NOTES: no nums.txt in $BIO_NOTES" >&2; exit 1; }
    A=$(sed -n 's/^corner=\([0-9.]*\).*/\1/p' "$BIO_NOTES/nums.txt" | head -1)
    PC=$(sed -n 's/^pc=\([-0-9.,]*\).*/\1/p' "$BIO_NOTES/nums.txt" | head -1)
    [ -n "$A" ] && [ -n "$PC" ] || { echo "FAIL BIO_NOTES: nums.txt has no corner= or pc= line" >&2; exit 1; }
    NUMS="$A,$PC"
    [ -f "$BIO_NOTES/out/extra.wld" ] && XFILE="$BIO_NOTES/out/extra.wld" # the tool's file, read where it is
    [ -f "$BIO_NOTES/../trioplan/out/extra.wld" ] && TFILE="$BIO_NOTES/../trioplan/out/extra.wld"
    if [ -n "${WL_DIR:-}" ] && [ -f "$WL_DIR/windylens.wld" ]; then WLD="$WL_DIR/windylens.wld"; fi
fi
"$CXX" -std=c++20 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -Werror -fsanitize=address,undefined \
  -fno-sanitize-recover=all -I "$HERE/.." -o "$B/biotar_test" "$HERE/biotar_test.cpp" -lvulkan
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 BIO_NUMS="$NUMS" BIO_XFILE="$XFILE" TRIO_XFILE="$TFILE" BIO_WLD="$WLD" BIO_LENS="${BIO_LENS:-}" \
  "$B/biotar_test" "$B/new"
