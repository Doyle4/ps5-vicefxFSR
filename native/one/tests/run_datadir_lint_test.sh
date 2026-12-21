#!/bin/bash
# run_datadir_lint_test.sh - every ViceFX path is under /data/viceFx (DATADIR-DESIGN-1218 3, the lint): no "/data/ps5-"
# in the payload, module, launcher or PC tools, except the few that must name the old place on purpose.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE/../../.."
bad=$(grep -rnI --include=*.c --include=*.h --include=*.inc --include=*.cpp --include=*.py --include=*.sh '/data/ps5-' \
        native third_party/lsfg-vk tester-package/tools |
      grep -v -e '/data/ps5-fg-testpad' \
              -e 'native/dxbc2spv/lsfg_cache.h:.*LSFG_OLD_FOLDER "/data/ps5-lsfg"' \
              -e 'native/m3b3/lsfg_test.cpp:.*strncmp(p, "/data/ps5-", 10)' \
              -e 'native/m3b3/lsfg_test.cpp:.*#define LSFG_FOLDER "/data/ps5-lsfg"' \
              -e 'native/one/tests/run_datadir_lint_test.sh:')
roots=$(grep -rnIE --include=*.c --include=*.h --include=*.inc --include=*.cpp '(ROOT|_DIR) +"/data/?"' native | grep -v -e 'VFX_OLD_DIR "/data"')
if [ -n "$bad$roots" ]; then
  printf '%s\n%s\n' "$bad" "$roots" | sed '/^$/d' | head -40
  echo "datadir lint: FAIL ($(printf '%s\n%s\n' "$bad" "$roots" | sed '/^$/d' | wc -l) lines)"
  exit 1
fi
echo "datadir lint: PASS (every path under /data/viceFx)"
