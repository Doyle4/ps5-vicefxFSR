#!/bin/bash
# Host test of the look tick and the LOOK & WORLD page (native/one/look_rows.h, native/m3b3/vt_look.h, menu_lk.h;
# ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.3, 3.4), under ASan + UBSan. EBOOT=<eboot.bin> also checks the site's
# 18 bytes in the eboot (read only).
#   bash native/m3b3/tests/run_lookfx_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-c++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -mavx2 -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined \
    -fno-sanitize-recover=all -o "$B/lookfx_test" "$HERE/lookfx_test.cpp"
"$B/lookfx_test"
