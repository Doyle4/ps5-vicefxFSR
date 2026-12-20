#!/bin/bash
# LENSFX (wx_fx.h, THIET-KE-LENSFX-1217.md 11): the rows' floats, tan_y, the depth of field's two UBO copies and plan,
# the CPU mirrors of f4_rcas.comp's vignettes and reads. Plain C++, no console.
#   bash native/m3b3/fsr4/tests/run_wx_fx_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I "$HERE/.." -o "$B/wx_fx_test" "$HERE/wx_fx_test.cpp"
ASAN_OPTIONS=detect_leaks=0 "$B/wx_fx_test"
