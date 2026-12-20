#!/bin/bash
# Host test of the payload's fsync'd early marks (native/one/early_mark.h, earlymark-1219). Needs gcc or clang.
#   bash native/one/tests/run_early_mark_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -pthread -fsanitize=address,undefined -o "$B/early_mark_test" \
  "$HERE/early_mark_test.c"
mkdir "$B/t"
"$B/early_mark_test" "$B/t"
