#!/bin/bash
# The module region guard (native/tools/region_check.py, 12-18): its self-test, then the newest payload this worktree
# built (native/one/ps5-fg-*.elf, not in git: none on a fresh checkout, only the self-test then). It fails above
# 47100 KiB - with Frame gen ON the game crashed at launch from 47424 KiB on, never at 47152 or less.
# REGION_ELF=<path> checks that file instead; REGION_MAX_KIB=<n> another limit.
#   bash native/tools/tests/run_region_check.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
T="$HERE/../region_check.py"
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
python3 -I "$HERE/region_check_selftest.py" "$T" "$B"
E=${REGION_ELF:-$(ls -t "$HERE"/../../one/ps5-fg-*.elf 2>/dev/null | grep -v '/ps5-fg-f0\.elf$' | head -1 || true)}
if [ -z "$E" ]; then echo "region: no payload built in this worktree - the self-test only"; exit 0; fi
S=/tmp/g6mod/lsfg/llvm-pie.elf # the last build's link (toolchain/fsr4/build-f1-wsl.sh): listed only when it is E's
if [ -f "$S" ]; then python3 -I "$T" "$E" --max-kib "${REGION_MAX_KIB:-47100}" --syms "$S"
else python3 -I "$T" "$E" --max-kib "${REGION_MAX_KIB:-47100}"; fi
