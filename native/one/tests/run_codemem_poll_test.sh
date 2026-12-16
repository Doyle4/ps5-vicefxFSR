#!/bin/bash
# Host test of the payload's side of the first stage's handshake (native/one/codemem.inc, VI-Patch step 2): the real
# one_stage_poll / one_codemem_world against a fake game memory - the all15 order (answer taken before the next poll),
# a fallback counted once, the world without a read-back, a good launch, a death after IN USE. Needs gcc or clang.
#   bash native/one/tests/run_codemem_poll_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ONE="$HERE/.."
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined \
  -I"$ONE" -I"$ONE/../m2r" -I"$ONE/../m3b2" -o "$B/codemem_poll_test" "$HERE/codemem_poll_test.c"
"$B/codemem_poll_test"
