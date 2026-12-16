#!/bin/bash
# F4t (ps5-fsr4-lite/THIET-KE-F4T-LSFG.md): the host test of f4t_pick.h - the generator of a block (f4s_block_gen's rule
# to the value while LSFG is not offered), the crash markers, can / target / reset, the menu state, the verdict, the
# placement and the chain's bytes.
#   bash native/m3b3/fsr4/tests/run_f4t_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/f4t_pick_test" "$HERE/f4t_pick_test.cpp"
"$B/f4t_pick_test"
