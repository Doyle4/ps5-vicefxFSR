#!/bin/bash
# F4o (2026-12-14): the host test of one generator at a time - f5_pick.h f5_tier_one (the launch layout for the
# Generator row's pick) and f4o_pick.h (free the generator the row left, then build the new one).
#   bash native/m3b3/fsr4/tests/run_f4o_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/f4o_pick_test" "$HERE/f4o_pick_test.cpp"
"$B/f4o_pick_test"
