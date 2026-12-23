#!/bin/bash
# Host test of the game builds known (native/one/game_build.h) and of the pick at launch (game_pick.inc), with the
# private table where the tree has it and without it. GB_ELF_0102 / GB_ELF_0103: the real eboots too.
#   bash native/one/tests/run_game_build_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
one() {
  "$CC" -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined "$@" -o "$B/t" "$HERE/game_build_test.c"
  "$B/t"
}
one -DGB_HAVE_0103=0
if [ -f "$HERE/../game_build_0103.h" ]; then one; fi
