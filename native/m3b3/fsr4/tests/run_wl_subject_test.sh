#!/bin/bash
# THE CHARACTER's distance (wl_subject.h, the lighting handoff 1217's add-2) on made-up memory: the slot, the frame, the
# ped, the 32 m sectors and every guard. No game bytes.   bash native/m3b3/fsr4/tests/run_wl_subject_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -o "$B/wl_subject_test" "$HERE/wl_subject_test.cpp"
ASAN_OPTIONS=detect_leaks=0 "$B/wl_subject_test"
