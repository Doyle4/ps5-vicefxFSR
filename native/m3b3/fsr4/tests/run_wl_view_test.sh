#!/bin/bash
# #17 the lens's own view: wl_view.h's pure math (THIET-KE-LENSVIEW-1218.md 8.1) - the focal length in a name, the
# lens's tangent, the view word's percent, the published pack, the third- and first-person words. Plain C++.
#   bash native/m3b3/fsr4/tests/run_wl_view_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I "$HERE/.." -o "$B/wl_view_test" "$HERE/wl_view_test.cpp"
ASAN_OPTIONS=detect_leaks=0 "$B/wl_view_test"
