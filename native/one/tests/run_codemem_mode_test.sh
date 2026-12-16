#!/bin/bash
# Host test of code memory's mode, state file and answer (native/one/codemem_mode.h, VI-Patch step 2): every transition
# of THIET-KE-VIPATCH-STEP2.md 4.1 from the file's text, 4.2's answer table with its reason texts, the fallback and the
# read-back. Needs gcc or clang.
#   bash native/one/tests/run_codemem_mode_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/codemem_mode_test" \
  "$HERE/codemem_mode_test.c"
"$B/codemem_mode_test"
