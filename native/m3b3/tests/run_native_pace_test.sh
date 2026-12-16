#!/bin/bash
# Host test of native_pace.h (I6: the FSR4-only mode's native pacing - the flip rate that holds the game's frame, the
# hook's entry delay), under ASan + UBSan:
#   bash native/m3b3/tests/run_native_pace_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -o "$B/native_pace_test" "$HERE/native_pace_test.cpp"
"$B/native_pace_test"
