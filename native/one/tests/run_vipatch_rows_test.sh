#!/bin/bash
# Host test of the table of VI-Patch's entries the payload and the menu share (native/one/vipatch_rows.h). Needs gcc
# or clang.
#   bash native/one/tests/run_vipatch_rows_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/vipatch_rows_test" \
  "$HERE/vipatch_rows_test.c"
"$B/vipatch_rows_test"
