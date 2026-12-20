#!/bin/bash
# Host test of volres.h (issue #16: Unclamped held ON below a 1440p render), under ASan + UBSan:
#   bash native/m3b3/tests/run_volres_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
FLAGS="-std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
"$CXX" $FLAGS -o "$B/t" "$HERE/volres_test.cpp" && "$B/t"
