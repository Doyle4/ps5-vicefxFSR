#!/bin/bash
# Host test of the settings tab's pure part (native/m3b3/stab.h; ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 8.1): the
# labels, the pages, the getter, value <-> index, the sync rule, the tab object, the pool guard. Under ASan + UBSan.
#   bash native/m3b3/tests/run_stab_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-c++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined \
    -fno-sanitize-recover=all -o "$B/stab_test" "$HERE/stab_test.cpp"
"$B/stab_test"
