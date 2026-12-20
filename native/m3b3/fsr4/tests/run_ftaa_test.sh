#!/bin/bash
# FILM-TAA step 6: the worker's decisions for the film over the game's TAA (ftaa_pick.h). Plain C++, no console.
#   bash native/m3b3/fsr4/tests/run_ftaa_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I "$HERE/.." -o "$B/ftaa_pick_test" "$HERE/ftaa_pick_test.cpp"
"$B/ftaa_pick_test"
