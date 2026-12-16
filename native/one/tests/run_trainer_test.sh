#!/bin/bash
# Host test of the Trainer's pure parts (native/one/trainer_rows.h: the story guard, the weather table, the slots file,
# the tick points' bytes and the jump over them, the id search, the module's address line). Needs gcc or clang.
#   bash native/one/tests/run_trainer_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/trainer_test" "$HERE/trainer_test.c" -lm
"$B/trainer_test"
