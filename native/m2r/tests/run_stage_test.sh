#!/bin/bash
# Host test of VI-Patch step 2's first stage (native/m2r/stage.c): its state machine against a fake game at -O0 and -O2
# (stage_host_test.c), then the blob rules on stage_blob.h and on a fresh build (build-stage.sh --check: no
# relocations, no RIP-relative access, the entry at 0, the placeholder once, at most STAGE_MAX bytes, the source hash
# current). Needs gcc or clang, and for the second part clang + ld.lld + llvm-objcopy / readelf / objdump / nm (LLVM_BIN).
#   bash native/m2r/tests/run_stage_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
M2R="$(cd "$HERE/.." && pwd)"
CC=${CC:-cc}
X86_FLAGS="-mno-red-zone -mgeneral-regs-only"
if [ "$(uname -m)" = "arm64" ] || [ "$(uname -m)" = "aarch64" ]; then X86_FLAGS=""; fi
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
# sp() reads the movabs immediate the payload patches; on the host point it at the test's g_stage instead
python3 -I -c '
import platform, sys
s = open(sys.argv[1]).read()
old = "__asm__ volatile(\"movabsq $0x5a5a4753425a5a5a, %0\" : \"=r\"(p)); /* STAGE_PLACEHOLDER */"
assert s.count(old) == 1, "sp() placeholder line not found in " + sys.argv[1]
s = s.replace(old, "extern struct stage_shared *g_stage; p = (uint64_t)(uintptr_t)g_stage;")
if platform.system() == "Darwin":
    s = s.replace("section(\".text.entry\"), ", "")
open(sys.argv[2], "w").write(s)' "$M2R/stage.c" "$B/stage_host.c"
# stage_shared.h is read by C and by C++ code (a nested struct in reg_shared.h once broke the C++ build): compile both
printf '#include "stage_shared.h"\nint stage_shared_bytes = (int)sizeof(struct stage_shared);\n' > "$B/h.c"
cp "$B/h.c" "$B/h.cpp"
$CC -std=c11 -Wall -Wextra -Werror -pedantic -I"$M2R" -c "$B/h.c" -o "$B/h_c.o"
${CXX:-c++} -std=c++11 -Wall -Wextra -Werror -pedantic -I"$M2R" -c "$B/h.cpp" -o "$B/h_cpp.o"
echo "== stage_shared.h compiles as C and as C++"
for opt in -O0 -O2; do
  # the stage with its own flags (as build-stage.sh, less the target), the test as a normal host program
  $CC $opt -fPIC -ffreestanding -fno-builtin -fno-stack-protector $X86_FLAGS -Wall -Wextra -Werror -I"$M2R" \
    -c "$B/stage_host.c" -o "$B/stage$opt.o"
  $CC $opt -Wall -Wextra -Werror -pthread -I"$M2R" -o "$B/t$opt" "$HERE/stage_host_test.c" "$B/stage$opt.o"
  mkdir -p "$B/run$opt"
  echo "== stage.c at $opt"
  "$B/t$opt" "$B/run$opt"
done
echo "== the blob"
bash "$M2R/build-stage.sh" --check
