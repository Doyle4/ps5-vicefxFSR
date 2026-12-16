#!/bin/bash
# Host test of the first stage's image (native/one/stage_image.h, VI-Patch step 2): built from the committed launch hook
# and module loader blobs, written to a temporary stage.img, summed as the stage sums it; then rebuilt here a second,
# independent way from the blob headers (Python) and compared byte for byte, with its own fnv1a-64. Needs gcc or clang
# and python3.
#   bash native/one/tests/run_stage_image_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NATIVE="$(cd "$HERE/../.." && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -o "$B/stage_image_test" \
  "$HERE/stage_image_test.c"
"$B/stage_image_test" "$B" | tee "$B/out.txt"
python3 -I - "$B/out.txt" "$NATIVE" <<'PY'
import re, sys
line = [l for l in open(sys.argv[1]).read().split("\n") if l.startswith("image ")]
assert len(line) == 1, "no image line from stage_image_test"
f = line[0].split()
path, base, nbytes, total = f[1], int(f[3], 16), int(f[5]), int(f[7], 16)
native = sys.argv[2]

def blob(header, name):
    t = open(f"{native}/{header}").read()
    body = t[t.index(name + "[] = {"):]
    body = body[:body.index("};")]
    return bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})\b", body.split("{", 1)[1]))

def define(header, name):
    m = re.search(r"#define\s+" + name + r"\s+(?:UINT64_C\()?(0x[0-9A-Fa-f]+)", open(f"{native}/{header}").read())
    return int(m.group(1), 16)

hook = blob("m2r/reghook_blob.h", "reghook_blob")
loader = blob("m3b2/threadblob_blob.h", "threadblob_blob")
le = lambda v: v.to_bytes(8, "little")
reg_ph, a_ph = le(define("m2r/reg_shared.h", "REG_PLACEHOLDER")), le(define("m3b2/alloc_shared.h", "A_PLACEHOLDER"))
hook2 = define("m2r/reg_shared.h", "REG_HOOK2_OFF")
assert hook2 == 0xC80 and len(hook) > hook2, f"hook2 at {hook2:#x}, launch hook {len(hook)} bytes"
assert hook.count(reg_ph) >= 1 and loader.count(a_ph) == 1, "placeholder counts"
want = bytearray(b"\xcc" * (0x1000 + len(loader)))
want[0:len(hook)] = hook.replace(reg_ph, le(base + 0xE7C6000))
want[0x1000:] = loader.replace(a_ph, le(base + 0xE7C7000))
img = open(path, "rb").read()
assert len(img) == nbytes == len(want) <= 0x2000, f"{len(img)} bytes, expected {len(want)}"
assert img == bytes(want), "stage.img differs from the image rebuilt from the blob headers"
# the module load's "fnv1a-64" basis, as its two sides write it (the game's thread and the payload): the stage's sum
# must be that one, whatever the published FNV basis is
bases = set()
for src in ("m3b2/threadblob.c", "m3b3/m3b3c.c"):
    bases |= {int(x) for x in re.findall(r"uint64_t sum = (\d+)ULL; /\* fnv1a-64", open(f"{native}/{src}").read())}
assert len(bases) == 1, f"the module load's fnv1a-64 bases: {bases}"
h = bases.pop()
for b in img:
    h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
assert h == total, f"the module load's fnv1a-64 of the file {h:#018x}, the builder said {total:#018x}"
print(f"PASS (python): stage.img {len(img)} bytes = the blobs rebuilt independently (launch hook {len(hook)}, "
      f"{hook.count(reg_ph)} placeholders; loader {len(loader)} at 0x1000, 1 placeholder), sum {h:#018x} as the "
      f"module load sums")
PY
