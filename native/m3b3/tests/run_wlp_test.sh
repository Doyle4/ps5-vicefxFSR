#!/bin/bash
# Host test of the lens picture card's pack reader, BC1 decode and compose (native/m3b3/wlp.h, #37). Made-up pictures
# only. Needs g++ or clang++.
#   bash native/m3b3/tests/run_wlp_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-c++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/wlp_test" "$HERE/wlp_test.cpp"
(cd "$B" && "$B/wlp_test")
