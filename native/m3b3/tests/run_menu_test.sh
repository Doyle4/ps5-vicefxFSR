#!/bin/bash
# Host test of the in-game menu's Game graphics pages (native/m3b3/menu_draw.h md_build_gg_pages, F4z2 part B): page
# and row states, lower-only choices, help widths, labels, md_render of every page, under ASan + UBSan. Needs g++ or
# clang++ with AVX2 (menu_draw.h's blends). Built three times: as the default build, as an FSR4 build (-DG6_FSR4_F4=1:
# its main page's Frame gen row - F5d's ON X4, THIET-KE-F5D-X4.md S7), and as the owner's LSFG build (-DG6_FSR4_LSFG=1,
# F4t: THIET-KE-F4T-LSFG.md 4.2 - LSFG's help in the Generator row; while LSFG is not offered the main page renders
# byte for byte as the FSR4 build's, checked with --dump).
#   bash native/m3b3/tests/run_menu_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-c++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -mavx2 -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined \
    -fno-sanitize-recover=all -o "$B/menu_test" "$HERE/menu_test.cpp"
"$CXX" -std=c++20 -O1 -g -mavx2 -Wall -Wextra -Werror -Wno-unused-function -DG6_FSR4_F4=1 \
    -fsanitize=address,undefined -fno-sanitize-recover=all -o "$B/menu_test_f4" "$HERE/menu_test.cpp"
"$CXX" -std=c++20 -O1 -g -mavx2 -Wall -Wextra -Werror -Wno-unused-function -DG6_FSR4_F4=1 -DG6_FSR4_LSFG=1 \
    -fsanitize=address,undefined -fno-sanitize-recover=all -o "$B/menu_test_f4t" "$HERE/menu_test.cpp"
echo "default build:"
"$B/menu_test"
echo "FSR4 build (G6_FSR4_F4=1):"
"$B/menu_test_f4"
echo "FSR4 + LSFG build (G6_FSR4_F4=1 G6_FSR4_LSFG=1):"
"$B/menu_test_f4t"
"$B/menu_test_f4" --dump "$B/main_f4.bin"
"$B/menu_test_f4t" --dump "$B/main_f4t.bin"
cmp "$B/main_f4.bin" "$B/main_f4t.bin" || { echo "F4t: the main page differs from the FSR4 build's while LSFG is not offered"; exit 1; }
echo "F4t: main page, Generator MOTION / LSFG / FSR3, LSFG not offered: byte for byte the FSR4 build's ($(stat -c %s "$B/main_f4.bin") bytes)"
