#!/bin/bash
# #21 Depth of field "Cinematics only": the cinematic test's v1 rule (wd_cine.h, THIET-KE-PCTAB-1217.md 3.3; pending
# console probe K2): the read, the threshold, the three-read state, D2's glue (the row). Plain C++, no console.
#   bash native/m3b3/fsr4/tests/run_wd_cine_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I "$HERE/.." -o "$B/wd_cine_test" "$HERE/wd_cine_test.cpp"
ASAN_OPTIONS=detect_leaks=0 "$B/wd_cine_test"
