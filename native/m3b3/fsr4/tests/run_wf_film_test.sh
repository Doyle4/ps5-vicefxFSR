#!/bin/bash
# WindyFilm's film colour, step 1 (WINDYFILM-PS5.md): wf_film.glsl run on lavapipe (wf_film_test.cpp).
#   bash native/m3b3/fsr4/tests/run_wf_film_test.sh                 # the synthetic tables only (no film data)
#   WF_LUTS=<dir> bash native/m3b3/fsr4/tests/run_wf_film_test.sh   # + the owner's 72 tables and vectors.tsv:
#       their sha256 against films.json first, then the 432 rows within 0.5 % of tri_*
# The tables are private: never copied into the repo; the test reads them where they are.
# Needs glslangValidator, spirv-val, g++, libvulkan-dev and mesa-vulkan-drivers (lavapipe), python3 for WF_LUTS.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
ICD=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
[ -f "$ICD" ] || { echo "no lavapipe ($ICD): apt install mesa-vulkan-drivers libvulkan-dev" >&2; exit 1; }
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
glslangValidator -V --target-env vulkan1.1 -o "$B/t.spv" "$HERE/wf_film_test.comp" > /dev/null
spirv-val --target-env vulkan1.1 "$B/t.spv"
L=${WF_LUTS:-}
if [ -n "$L" ]; then
  python3 -I - "$L" <<'PY'
import hashlib, json, os, sys
d = sys.argv[1]
films = json.load(open(os.path.join(d, "films.json")))
bad = [f["file"] for f in films if hashlib.sha256(open(os.path.join(d, f["file"]), "rb").read()).hexdigest() != f["sha256"]]
assert len(films) == 72 and [f["id"] for f in films] == list(range(1, 73)), "films.json: not ids 1..72"
if bad:
    sys.exit("sha256 differs from films.json: " + " ".join(bad))
print("tables: 72 sha256 as films.json")
PY
fi
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
  -o "$B/wf_film_test" "$HERE/wf_film_test.cpp" -lvulkan
VK_ICD_FILENAMES="$ICD" ASAN_OPTIONS=detect_leaks=0 "$B/wf_film_test" "$B/t.spv" "$L"
