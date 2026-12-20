#!/bin/bash
# Host test of the settings tab's install (native/one/stab_rows.h; ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 4.6, 8.1):
# the plan, the order and the three steps of the writes, another mod's tab, failing writes and the put-back, the probe
# mode, the handshake file. EBOOT=<eboot.elf> also checks the sites' bytes in the eboot (read only). Needs gcc or clang.
#   bash native/one/tests/run_stab_hook_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -o "$B/stab_hook_test" "$HERE/stab_hook_test.c"
"$B/stab_hook_test"
