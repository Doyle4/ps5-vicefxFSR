#!/bin/bash
# Moving shadows on generated frames (issue #4): shadow_fg_test.cpp runs MOTION's pass 6 (mvfg_spv_f4i.h, MOTION
# beside FSR4) and FSR3's pass 16 (fsr3_spv_f4s.h) on lavapipe over synthetic scenes and scores the shadows against
# the truth at time t. Needs libvulkan-dev, mesa-vulkan-drivers, g++ and python3 (PIL optional, for PNG crops).
#   bash native/m3b3/tests/run_shadow_fg_test.sh                  # the committed headers: report only
#   bash native/m3b3/tests/run_shadow_fg_test.sh --check <rev>    # <rev>'s headers (git) as "before": fail unless
#                                                                 # every flicker scene improves, no control worsens
#   SHADOW_OUT=dir keeps the crops; SHADOW_BITS / SHADOW_FBITS = hex bits OR'd into MOTION's / FSR3's switches;
#   SHADOW_ONLY=scene[,scene..] runs those; SHADOW_SRC=1 compiles the live mvfg.comp (MVFG_DEFS="-DMVFG_SF_TAPS=4" ..,
#   SHADOW_COMP=file another copy of it); SHADOW_GRAIN=<image>[:x0,y0,x1,y1[:gain]] grounds the grain scenes on a
#   real frame (else a procedural texture).
# Known with --check (bit 30, 40000000), 2026-12-13: glare-move fails its |on - off| gate (a soft glare moving without
# vectors is crossfaded; its error against the truth falls 10.9 -> 2.8 / 5.9) - open, the console decides. The
# procedural grain is harsher than a game's ground: grain-pan / grain-drive report 3-7 % changed against the 1 % gate,
# with detail up and error down (the crossfaded pixels move toward the truth); on a real frame's ground (GTA VI,
# 2900,1830-3540,2110 of a 4K FSR4 capture, gain 1.8) they change 0.27-0.97 %.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
M3="$(cd "$HERE/.." && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
OUT=${SHADOW_OUT:-$B/out}
mkdir -p "$OUT"
spv_out() { # <header file> <array name> <out.spv>
  python3 -I - "$1" "$2" "$3" <<'EOF'
import re, struct, sys
src = open(sys.argv[1]).read()
m = re.search(r"static const uint32_t %s\[\] = \{(.*?)\};" % re.escape(sys.argv[2]), src, re.S)
if not m:
    sys.exit(0)
w = [int(x, 16) for x in re.findall(r"0x[0-9a-f]{8}", m.group(1))]
open(sys.argv[3], "wb").write(struct.pack("<%dI" % len(w), *w))
EOF
}
if [ -n "${SHADOW_SRC:-}" ]; then
  # the live mvfg.comp's pass 6, compiled as gen_mvfg_spv_h.sh compiles mvfg_spv_f4i.h's (for trying a change before
  # the header is regenerated)
  glslangValidator -V --target-env vulkan1.1 -DPASS=6 -DMVFG_RW=1920u -DMVFG_RH=1080u -DUIMO_DMW=960 -DUIMO_DMH=540 \
    -DUIMO_3T=1 ${MVFG_DEFS:-} -o "$B/mv6.raw" "${SHADOW_COMP:-$M3/mvfg.comp}" > "$B/glslang.log" || { cat "$B/glslang.log"; exit 1; }
  spirv-opt -Os --strip-debug --target-env=vulkan1.1 "$B/mv6.raw" -o "$B/mv6.spv"
  echo "pass 6 from the live mvfg.comp: $(( $(stat -c %s "$B/mv6.spv") / 4 )) words"
else
  spv_out "$M3/mvfg_spv_f4i.h" g_mvfg_spv6 "$B/mv6.spv"
fi
spv_out "$M3/fsr3_spv_f4s.h" g_fsr3_spv16 "$B/p16.spv"
[ -s "$B/mv6.spv" ] || { echo "no pass 6 in mvfg_spv_f4i.h" >&2; exit 1; }
ARGS=("$OUT" "$B/mv6.spv")
[ -s "$B/p16.spv" ] && ARGS+=("$B/p16.spv")
if [ "${1:-}" = "--check" ]; then
  REV=${2:?usage: --check <git rev>}
  REL=$(cd "$M3" && git rev-parse --show-prefix)
  (cd "$M3" && git show "$REV:${REL}mvfg_spv_f4i.h") > "$B/before_mv.h"
  (cd "$M3" && git show "$REV:${REL}fsr3_spv_f4s.h") > "$B/before_f3.h"
  spv_out "$B/before_mv.h" g_mvfg_spv6 "$B/mv6-before.spv"
  spv_out "$B/before_f3.h" g_fsr3_spv16 "$B/p16-before.spv"
  ARGS+=(--check "$B/mv6-before.spv")
  [ -s "$B/p16-before.spv" ] && ARGS+=("$B/p16-before.spv")
fi
[ -n "${SHADOW_BITS:-}" ] && ARGS+=(--mvfg-bits "$SHADOW_BITS")
[ -n "${SHADOW_FBITS:-}" ] && ARGS+=(--fsr3-bits "$SHADOW_FBITS")
[ -n "${SHADOW_ONLY:-}" ] && ARGS+=(--only "$SHADOW_ONLY")
if [ -n "${SHADOW_GRAIN:-}" ]; then
  # SHADOW_GRAIN=<image>[:x0,y0,x1,y1[:gain]] - a real frame's ground for the grain scenes (PIL); else a procedural one
  IFS=: read -r GI GBOX GGAIN <<< "$SHADOW_GRAIN"
  python3 -I - "$GI" "${GBOX:-}" "${GGAIN:-1}" "$B/grain.rgb" > "$B/grain.dim" <<'EOF'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
if sys.argv[2]:
    im = im.crop(tuple(int(v) for v in sys.argv[2].split(",")))
open(sys.argv[4], "wb").write(im.tobytes())
print(im.size[0], im.size[1], sys.argv[3])
EOF
  read -r GW GH GG < "$B/grain.dim"
  ARGS+=(--grain "$B/grain.rgb" "$GW" "$GH" "$GG")
fi
[ -n "${SHADOW_LABEL:-}" ] && ARGS+=(--label "$SHADOW_LABEL")
"$CXX" -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -Werror -o "$B/shadow_fg_test" "$HERE/shadow_fg_test.cpp" -lvulkan -pthread
VK_ICD_FILENAMES="$ICD" "$B/shadow_fg_test" "${ARGS[@]}"
if [ -n "${SHADOW_OUT:-}" ] && python3 -c "import PIL" 2>/dev/null; then
  python3 -I - "$OUT" <<'EOF'
import glob, os, sys
from PIL import Image
for p in glob.glob(os.path.join(sys.argv[1], "*.ppm")):
    Image.open(p).save(p[:-4] + ".png")
    os.remove(p)
EOF
fi
