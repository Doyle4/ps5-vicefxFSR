#!/bin/bash
# MOTION's pass 0 at a source above the ring (option C, THIET-KE-FGC-1440-1217.md) on lavapipe: fg_down_gpu_test.cpp
# runs g_mvfg_spv0 of mvfg_spv_f4i.h (MOTION beside FSR4) against fg_down.h's mirror. Needs libvulkan-dev,
# mesa-vulkan-drivers, g++ and python3.
#   bash native/m3b3/tests/run_fg_down_gpu_test.sh                # the committed header
#   bash native/m3b3/tests/run_fg_down_gpu_test.sh --check <rev>  # also: <rev>'s pass 0 writes the same words for a
#                                                                 # source within the ring, and mvfg_spv.h's 14 passes
#                                                                 # (the other builds) are <rev>'s word for word
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
M3="$(cd "$HERE/.." && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
spv_out() { # <header file> <array name> <out.spv>
  python3 -I - "$1" "$2" "$3" <<'PY'
import re, struct, sys
src = open(sys.argv[1]).read()
m = re.search(r"static const uint32_t %s\[\] = \{(.*?)\};" % re.escape(sys.argv[2]), src, re.S)
if not m:
    sys.exit(0)
w = [int(x, 16) for x in re.findall(r"0x[0-9a-f]{8}", m.group(1))]
open(sys.argv[3], "wb").write(struct.pack("<%dI" % len(w), *w))
PY
}
spv_out "$M3/mvfg_spv_f4i.h" g_mvfg_spv0 "$B/p0.spv"
[ -s "$B/p0.spv" ] || { echo "no pass 0 in mvfg_spv_f4i.h" >&2; exit 1; }
grep -q '^#define MVFG_SPV_DOWNSNAP 1' "$M3/mvfg_spv_f4i.h" || { echo "mvfg_spv_f4i.h was not built with MVFG_DOWNSNAP" >&2; exit 1; }
ARGS=("$B/p0.spv")
if [ "${1:-}" = "--check" ]; then
  REV=${2:?usage: --check <git rev>}
  # a worktree made on Windows has a .git file WSL's git cannot follow: then Windows' git.exe reads it
  GIT=git; (cd "$M3" && git rev-parse --show-prefix > /dev/null 2>&1) || GIT=git.exe
  REL=$(cd "$M3" && $GIT rev-parse --show-prefix | tr -d '\r')
  (cd "$M3" && $GIT show "$REV:${REL}mvfg_spv_f4i.h" | tr -d '\r') > "$B/before_f4i.h"
  (cd "$M3" && $GIT show "$REV:${REL}mvfg_spv.h" | tr -d '\r') > "$B/before.h"
  spv_out "$B/before_f4i.h" g_mvfg_spv0 "$B/p0-before.spv"
  ARGS+=(--check "$B/p0-before.spv")
  # D: the other builds' header (2560x1440 ring, no downsample): every pass word for word as <rev>'s; and the F4i
  # header's passes 1..13
  python3 -I - "$B/before.h" "$M3/mvfg_spv.h" "$B/before_f4i.h" "$M3/mvfg_spv_f4i.h" <<'PY'
import re, sys
def load(p):
    t = open(p).read()
    return {int(m.group(1)): m.group(2) for m in re.finditer(r"g_mvfg_spv(\d+)\[\] = \{(.*?)\};", t, re.S)}
a, b, c, d = (load(p) for p in sys.argv[1:5])
bad = [p for p in a if a[p] != b.get(p)] + ["f4i %d" % p for p in c if p and c[p] != d.get(p)]
print("D: mvfg_spv.h passes 0..13 and mvfg_spv_f4i.h passes 1..13 as before:", "yes" if not bad else "NO " + str(bad))
sys.exit(1 if bad else 0)
PY
fi
"$CXX" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Werror -o "$B/fg_down_gpu_test" "$HERE/fg_down_gpu_test.cpp" -lvulkan
VK_ICD_FILENAMES="$ICD" "$B/fg_down_gpu_test" "${ARGS[@]}"
