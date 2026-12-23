#!/bin/bash
# F4t (ps5-fsr4-lite/THIET-KE-F4T-LSFG.md 2.1): host test of patch_lsfg_diet.py on the repo's vendored LSFG sources
# (third_party/lsfg-vk) - in a private temporary copy, never /tmp/lsfg-src (a payload build may be using it):
#   (1) the patch chain of an FSR4 + LSFG build in setup.sh's order applies (every anchor exactly once);
#   (2) a second run of patch_lsfg_diet.py finds its tag and changes nothing;
#   (3) a copy with one of its anchors broken makes it fail, and it writes no file there;
#   (4) the patched sources have what the module calls (AttachDietChain, RecordDietGeneration, the placement hooks,
#       the build's budgets before each compile).
# Needs python3 only.
#   bash native/m3b3/tests/run_lsfg_patch_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
M3="$(cd "$HERE/.." && pwd)"
SRC="$(cd "$M3/../../third_party/lsfg-vk" && pwd)"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
stage() # $1: the folder the sources go to; the scripts are rewritten to it in $1.py/
{
  mkdir -p "$1" "$1.py"
  cp "$SRC"/*.h "$SRC"/*.cpp "$1/"
  for s in patch_backend patch_chain patch_common patch_mipmaps patch_lsfg_host patch_lsfg_output_tiled \
           patch_lsfg_multigen patch_lsfg_ring3 patch_lsfg_mvfg patch_lsfg_store patch_lsfg_diet; do
    sed "s#/tmp/lsfg-src/#$1/#g; s#/tmp/lsfg-src#$1#g" "$M3/$s.py" > "$1.py/$s.py"
  done
}
run_chain() # $1: the folder; setup.sh's order for G6_MULTIGEN=1 G6_INLINE=1 G6_MVFG=1 G6_FSR4_FG=1 G6_FSR4_LSFG=1
{
  for s in patch_backend patch_chain patch_common patch_mipmaps patch_lsfg_host patch_lsfg_output_tiled \
           patch_lsfg_multigen patch_lsfg_ring3 patch_lsfg_mvfg patch_lsfg_store; do
    python3 -I "$1.py/$s.py" > /dev/null
  done
}
sums() { (cd "$1" && sha256sum *.h *.cpp); }

# (1)
A="$T/a"; stage "$A"; run_chain "$A"
python3 -I "$A.py/patch_lsfg_diet.py" > "$T/run1.txt"
grep -q "lsfg_backend.cpp" "$T/run1.txt" || { echo "FAIL: the diet patch did not patch lsfg_backend.cpp"; cat "$T/run1.txt"; exit 1; }
echo "(1) the chain + patch_lsfg_diet.py applied: $(grep -c "patched" "$T/run1.txt") files"
# (2)
sums "$A" > "$T/s1.txt"
python3 -I "$A.py/patch_lsfg_diet.py" > "$T/run2.txt"
sums "$A" > "$T/s2.txt"
cmp -s "$T/s1.txt" "$T/s2.txt" || { echo "FAIL: a second run changed the sources"; diff "$T/s1.txt" "$T/s2.txt"; exit 1; }
[ "$(grep -c "already patched" "$T/run2.txt")" -ge 1 ] || { echo "FAIL: a second run did not say already patched"; exit 1; }
echo "(2) a second run changes nothing"
# (3) one anchor broken (the backend's Destroy): the script fails and leaves the copy as it was
B="$T/b"; stage "$B"; run_chain "$B"
sed -i 's/^void Backend::Destroy()$/void Backend::DestroyRenamed()/' "$B/lsfg_backend.cpp"
grep -q "DestroyRenamed" "$B/lsfg_backend.cpp" || { echo "FAIL: the test could not break the anchor"; exit 1; }
sums "$B" > "$T/b1.txt"
if python3 -I "$B.py/patch_lsfg_diet.py" > "$T/run3.txt" 2>&1; then
  echo "FAIL: patch_lsfg_diet.py succeeded with a broken anchor"; cat "$T/run3.txt"; exit 1
fi
sums "$B" > "$T/b2.txt"
cmp -s "$T/b1.txt" "$T/b2.txt" || { echo "FAIL: the failed run wrote a file"; diff "$T/b1.txt" "$T/b2.txt"; exit 1; }
for f in lsfg_backend.cpp lsfg_backend.h; do
  grep " $f\$" "$T/b1.txt" > "$T/x1"; grep " $f\$" "$T/b2.txt" > "$T/x2"
  cmp -s "$T/x1" "$T/x2" || { echo "FAIL: the failed run wrote $f"; exit 1; }
done
echo "(3) a broken anchor fails ($(tail -1 "$T/run3.txt" | cut -c1-100))"
# (4)
for w in "bool Backend::AttachDietChain" "bool Backend::RecordDietGeneration" "u64 Backend::RecordDietShared" \
         "void Backend::DetachDietChain" "DetachDietChain(); /\\* F4t diet chain"; do
  grep -q "$w" "$A/lsfg_backend.cpp" || { echo "FAIL: lsfg_backend.cpp has no '$w'"; exit 1; }
done
# issue 29 (LSFG x3 / x4): every generation of two and three a block has its target, one is recorded a call
grep -q "bool Backend::RecordDietGeneration(VkCommandBuffer cmd, u64 n, u32 gens, u32 g)" "$A/lsfg_backend.cpp" &&
  grep -q "bool RecordDietGeneration(VkCommandBuffer cmd, u64 n, u32 gens = 1, u32 g = 0);" "$A/lsfg_backend.h" &&
  grep -q "m_dchain->SetTarget(m_device, gens, g, 0, OutputView(g, 0), prev);" "$A/lsfg_backend.cpp" &&
  grep -q "m_dchain->DispatchGeneration(cmdbuf, n - 1, gens, g, 0, o->Handle(), o->Extent());" "$A/lsfg_backend.cpp" ||
  { echo "FAIL: the x3 / x4 targets or the generation argument are missing"; exit 1; }
grep -q "constexpr size_t LSFG_MAX_GENERATIONS = 3;" "$A/lsfg_common.h" || { echo "FAIL: the chain holds other than three"; exit 1; }
[ "$(grep -c "lsfg_alloc_note(device.allocator" "$A/lsfg_vk.cpp")" = 3 ] || { echo "FAIL: not three makers noted"; exit 1; }
grep -q "AddSampledView" "$A/lsfg_common.h" || { echo "FAIL: no AddSampledView"; exit 1; }
# 2026-12-14: the build's budgets before each compile - weak (no F4t, no symbol: the pass compiles as before), once,
# right before the compile's arena scope
grep -q '^extern "C" __attribute__((weak)) const char\* lsfg_f4t_compile_check(void);' "$A/lsfg_common.cpp" ||
  { echo "FAIL: no weak lsfg_f4t_compile_check"; exit 1; }
[ "$(grep -c "lsfg_f4t_compile_check()" "$A/lsfg_common.cpp")" = 1 ] || { echo "FAIL: the check is not called once"; exit 1; }
grep -A7 "if (device.Ok() && lsfg_f4t_compile_check)" "$A/lsfg_common.cpp" | grep -q "pipeline = CreateComputePipeline(" ||
  { echo "FAIL: the check is not right before the compile"; exit 1; }
echo "(4) the module's calls are there (3 makers placed and noted, the build's budgets checked before each compile)"
echo "lsfg patch test: PASS"
