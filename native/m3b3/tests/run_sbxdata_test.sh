#!/bin/bash
# Host test of the game sandbox mount (native/m3b3/sbxdata.h, issue 30). Needs cc.
#   bash native/m3b3/tests/run_sbxdata_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -DSBX_ROOT="\"$B/sandbox\"" \
  -DSBX_HOST="\"$B/host\"" -o "$B/sbxdata_test" "$HERE/sbxdata_test.c"
"$B/sbxdata_test"
