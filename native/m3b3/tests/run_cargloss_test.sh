#!/bin/bash
# Host test of cargloss.h (route C of the glossy cars): the encoder, the block's math, the copy, the tables' switch,
# the ini (and the default ps5-cargloss.ini beside cargloss.inc = the built-in presets).
#   bash native/m3b3/tests/run_cargloss_test.sh
# With llvm-mc-18 on the PATH the whole stage-3 block is also assembled by llvm and compared byte for byte.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/cargloss_test" "$HERE/cargloss_test.cpp"
"$B/cargloss_test" --asm "$B/block.s" --bin "$B/block.bin" --ini "$HERE/../ps5-cargloss.ini"
if command -v llvm-mc-18 >/dev/null 2>&1; then
    llvm-mc-18 -triple=amdgcn -mcpu=gfx1013 -mattr=+wavefrontsize64 -show-encoding "$B/block.s" > "$B/block.lst"
    "$B/cargloss_test" --llvm "$B/block.lst" --bin "$B/block.bin"
else
    echo "llvm-mc-18 not here: the block's words checked by the fixed vectors only"
fi
