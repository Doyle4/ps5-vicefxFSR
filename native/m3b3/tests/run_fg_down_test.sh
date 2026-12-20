#!/bin/bash
# Host test of fg_down.h (option C: frame generation at a render above MOTION's ring - the size gate and pass 0's
# downsample math), under ASan + UBSan:
#   bash native/m3b3/tests/run_fg_down_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -o "$B/fg_down_test" "$HERE/fg_down_test.cpp" -lm
"$B/fg_down_test"
