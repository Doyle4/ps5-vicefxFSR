#!/bin/bash
# Every fixed game address in the sources goes through GB(..) and, where the tree has the private table, has a place on
# the other build (native/tools/tests/game_build_check.py). Reads the sources only.
#   bash native/tools/tests/run_game_build_check.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
python3 -I "$HERE/game_build_check.py"
