#!/bin/bash
# Host test of cgp_scan.h (probe cgp1: the programs of a captured frame and where their PGM_LO/HI come from), under
# ASan + UBSan:
#   bash native/m3b3/tests/run_cgp_scan_test.sh
#   bash native/m3b3/tests/run_cgp_scan_test.sh --emit <file>   (also writes the synthetic ps5-cgp.bin for the decoder test)
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
FLAGS="-std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
"$CXX" $FLAGS -o "$B/t" "$HERE/cgp_scan_test.cpp"
"$B/t"
if [ "${1:-}" = "--emit" ] && [ -n "${2:-}" ]; then
  "$B/t" --emit "$2"
  echo "cgp_scan_test: wrote $2"
fi
