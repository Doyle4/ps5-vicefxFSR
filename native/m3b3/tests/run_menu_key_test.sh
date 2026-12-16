#!/bin/bash
# Host test of menu_key.h (the Menu button row: which buttons open the in-game menu - L1 + R1 + touchpad, the same held
# 1 s, L3 + R3, L3 + R3 held 1 s - press orders, hold timing, cancelling, masking, closing, the switches), under ASan +
# UBSan:
#   bash native/m3b3/tests/run_menu_key_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -o "$B/menu_key_test" "$HERE/menu_key_test.cpp"
"$B/menu_key_test" "$HERE/../../one/settings.inc"
