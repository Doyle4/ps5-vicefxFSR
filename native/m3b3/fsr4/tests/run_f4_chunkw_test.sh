#!/bin/bash
# fx-crash 3: f4_chunkw.h (the flicker dump in 4 KiB chunks) writes the same bytes as one buffer written once.
#   bash native/m3b3/fsr4/tests/run_f4_chunkw_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-format-truncation -Werror \
  -fsanitize=address,undefined -fno-sanitize-recover=all \
  -o "$B/f4_chunkw_test" "$HERE/f4_chunkw_test.cpp"
ASAN_OPTIONS=detect_leaks=0 "$B/f4_chunkw_test" "$B"
