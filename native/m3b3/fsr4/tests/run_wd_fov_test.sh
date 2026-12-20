#!/bin/bash
# G6 live field of view (wd_fov.h, FABLE-LIVEFOV-DESIGN.md 6): the upscaler inputs' angle, its guards, the DOF circle scale
# and natural vignetting's tan at it. Plain C++, no console.
#   bash native/m3b3/fsr4/tests/run_wd_fov_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I "$HERE/.." -o "$B/wd_fov_test" "$HERE/wd_fov_test.cpp"
ASAN_OPTIONS=detect_leaks=0 "$B/wd_fov_test"
