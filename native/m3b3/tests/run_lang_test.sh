#!/bin/bash
# Host test of the menu's Language row (menu_lang.h, menu_draw.h's text, lang/zh-Hans.bin), as the default build and as an
# FSR4 build, under ASan + UBSan; and the pack holds what lang/zh-Hans.json says. Needs g++ or clang++ with AVX2.
#   bash native/m3b3/tests/run_lang_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-c++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
python3 -I "$HERE/../lang/gen_lang_pack.py" --check zh-Hans
F="-std=c++20 -O1 -g -mavx2 -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=all"
"$CXX" $F -o "$B/lang_test" "$HERE/lang_test.cpp" & P1=$!
"$CXX" $F -DG6_FSR4_F4=1 -o "$B/lang_test_f4" "$HERE/lang_test.cpp" & P2=$!
wait $P1; wait $P2
echo "default build:"; "$B/lang_test" "$HERE/../lang/zh-Hans.bin"
echo "FSR4 build:"; "$B/lang_test_f4" "$HERE/../lang/zh-Hans.bin"
