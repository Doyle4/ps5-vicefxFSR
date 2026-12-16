#!/bin/bash
# Host test of the room check the payload's gate and the menu share (native/one/vp_room.h): VI-Patch v1.9.5's code
# ranges against frame generation's pieces, 120 / 80 / 32 combinations, the menu's way = the payload's. Needs gcc or
# clang.
#   bash native/one/tests/run_vp_room_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/vp_room_test" "$HERE/vp_room_test.c"
"$B/vp_room_test"
