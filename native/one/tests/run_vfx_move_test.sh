#!/bin/bash
# run_vfx_move_test.sh - vfx_move.inc on the host (a temporary /data in /tmp)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
gcc -std=c11 -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -o /tmp/vfx_move_test.bin "$HERE/vfx_move_test.c"
g++ -std=c++20 -fsyntax-only -Wall -Wextra -Werror -x c++ -DVFX_MOVE_LATE_ONLY=1 "$HERE/../vfx_move.inc" # the module includes it from C++
/tmp/vfx_move_test.bin
