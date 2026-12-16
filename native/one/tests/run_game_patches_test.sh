#!/bin/bash
# Host test of the generated game patch table (native/one/game_patches.h): the Field of view group, the lock tables,
# line lengths and overlaps. EBOOT=<eboot.bin of 01.002.001> (read only) also checks every line's original bytes.
# Needs gcc or clang.
#   bash native/one/tests/run_game_patches_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/game_patches_test" \
  "$HERE/game_patches_test.c"
"$B/game_patches_test"
