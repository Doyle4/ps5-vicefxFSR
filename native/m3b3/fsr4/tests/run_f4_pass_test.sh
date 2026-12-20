#!/bin/bash
# FILM-TAA step 3: f4_pass.comp (the TAA output into the mu-law copy) against f4_rcas.comp's decode - the CPU mirror
# (f4_pass.h) through the copy's half float, the kernel's SPIR-V valid, and the same literals in all three files.
#   bash native/m3b3/fsr4/tests/run_f4_pass_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
F="$HERE/.."
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
fails=0
for lit in 8.51788 0.117399998 150.0; do
    for f in f4_pass.comp f4_pass.h f4_rcas.comp; do
        l=$lit; [ "$f" = f4_rcas.comp ] && [ "$lit" = 0.117399998 ] && l=8.51788 # rcas only decodes (exp2 with MU)
        grep -qF "$l" "$F/$f" || { echo "FAIL: $f does not hold $l"; fails=$((fails + 1)); }
    done
done
grep -qF 'wf_pre(texelFetch(r_exposure, ivec2(7, 0), 0).r)' "$F/f4_pass.comp" ||
    { echo "FAIL: f4_pass.comp does not take the pre-exposure as f4_rcas.comp"; fails=$((fails + 1)); }
grep -qF 'wf_pre(texelFetch(r_input_exposure, ivec2(7, 0), 0).r)' "$F/f4_rcas.comp" ||
    { echo "FAIL: f4_rcas.comp's exposureValue moved"; fails=$((fails + 1)); }
if command -v glslangValidator > /dev/null; then
    glslangValidator -V --target-env vulkan1.1 -o "$B/f4_pass.spv" "$F/f4_pass.comp" > "$B/log" || { cat "$B/log"; fails=$((fails + 1)); }
    command -v spirv-val > /dev/null && { spirv-val --target-env vulkan1.1 "$B/f4_pass.spv" || fails=$((fails + 1)); }
fi
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I "$HERE/.." -o "$B/f4_pass_test" "$HERE/f4_pass_test.cpp"
"$B/f4_pass_test" || fails=$((fails + 1))
if [ $fails -gt 0 ]; then echo "$fails f4_pass checks FAILED"; exit 1; fi
echo "all f4_pass checks passed"
