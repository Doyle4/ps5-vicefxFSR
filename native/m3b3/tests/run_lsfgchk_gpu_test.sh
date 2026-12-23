#!/bin/bash
# The LSFG check (mvfg.comp PASS 14: the UI held, LSFG's wrong pixels replaced) and the LSFG Guard (PASS 9) on lavapipe: lsfgchk_gpu_test.cpp runs
# the words of mvfg_spv_f4i.h. Needs libvulkan-dev, mesa-vulkan-drivers, g++ and python3.
#   bash native/m3b3/tests/run_lsfgchk_gpu_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
python3 -I - "$HERE/../mvfg_spv_f4i.h" "$B" <<'PY'
import re, struct, sys
s = open(sys.argv[1]).read()
for p in (14, 9):
    m = re.search(r"static const uint32_t g_mvfg_spv%d\[\] = \{(.*?)\};" % p, s, re.S)
    w = [int(x, 16) for x in re.findall(r"0x[0-9a-f]{8}", m.group(1))]
    open("%s/p%d.spv" % (sys.argv[2], p), "wb").write(struct.pack("<%dI" % len(w), *w))
PY
"$CXX" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Werror -o "$B/lsfgchk_gpu_test" "$HERE/lsfgchk_gpu_test.cpp" -lvulkan
VK_ICD_FILENAMES="$ICD" "$B/lsfgchk_gpu_test" "$B/p14.spv" "$B/p9.spv"
