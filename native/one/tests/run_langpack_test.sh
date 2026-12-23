#!/bin/bash
# Host test of native/one/langpack.inc (the menu's language pack written to /data) under ASan + UBSan.
#   bash native/one/tests/run_langpack_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -DLANG_ZH_BIN="\"$HERE/../../m3b3/lang/zh-Hans.bin\"" -o "$B/langpack_test" "$HERE/langpack_test.c"
cd "$B" && ./langpack_test
