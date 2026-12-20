#!/bin/bash
# Step B, the depth of field (wd_dof.h): the block's dispatch order, the layout, the constants, the easing, the plan, the
# UBO split, the character's guards. Plain C++, no console.   bash native/m3b3/fsr4/tests/run_wd_dof_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I "$HERE/.." -o "$B/wd_dof_test" "$HERE/wd_dof_test.cpp"
ASAN_OPTIONS=detect_leaks=0 "$B/wd_dof_test"
