#!/bin/bash
# Host test of the module placement and the flip-hook pool choice (native/m3b3/modregion.h). Needs cc.
#   bash native/m3b3/tests/run_modregion_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/modregion_test" "$HERE/modregion_test.c"
(cd "$B" && "$B/modregion_test")
