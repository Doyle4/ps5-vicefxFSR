#!/bin/bash
# A live upscaler switch FSR4-SOLIZ (S3_stu4) <-> FSR4 FULL (P5h_4) against heap.cpp's compile arena, on REAL compiles
# (2026-12-17, handoff 6.3: all28 exited with exit(0x8b) at P5h_4's p9 after S3_stu4 was freed, old arena cut 81920/81920).
# Same tools as run_arena_trace.sh (host RADV/ACO for a GFX1013 null device, mallocs traced, replayed through heap.cpp).
# Session order: the shared FSR4 kernels (exp .. hist), S3_stu4's 13 at launch, then P5h_4's 14 (SOLIZ -> FULL),
# S3_stu4's 13 (FULL -> SOLIZ), and so on for 3 round trips. Needs the run14 chains (~/ps5vk/run14 or RUN14).
#   bash native/m3b3/tests/run_switch_trace.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
RUN14=${RUN14:-$HOME/ps5vk/run14}; STU=${F4_STU:-f4n_kgc1sel}; TEA=${F4_TEA:-f4ut}
# GFX1013 needs Mesa 25 (.27); Ubuntu 24.04's Mesa 24.0 only knows NAVI10 (gfx1010, the same RDNA1 / ACO path): used
# then. RADV_FAMILY overrides.
FAM=${RADV_FAMILY:-gfx1013}
strings /usr/lib/x86_64-linux-gnu/libvulkan_radeon.so 2>/dev/null | grep -qix gfx1013 || FAM=${RADV_FAMILY:-NAVI10}
ICD=$(ls /usr/share/vulkan/icd.d/radeon_icd*.json 2>/dev/null | head -1 || true)
if [ -z "$ICD" ] || ! command -v glslangValidator >/dev/null || [ ! -f /usr/include/vulkan/vulkan.h ] ||
   [ ! -f "$RUN14/$STU/jobs.txt" ] || [ ! -f "$RUN14/$TEA/jobs.txt" ]; then
    echo "SKIP: needs RADV, glslangValidator, vulkan headers and the run14 chains ($RUN14/$STU, $RUN14/$TEA)"; exit 0
fi
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
gcc -O2 -shared -fPIC -o "$B/mtrace.so" "$HERE/arena_trace/mtrace.c"
gcc -O2 -o "$B/rcomp" "$HERE/arena_trace/rcomp.c" -lvulkan -ldl
build() {
    g++ -O2 -std=c++17 -c -DLSFG_HEAP_TEST -Dmalloc=lsfg_malloc -Dfree=lsfg_free -Dcalloc=lsfg_calloc -Drealloc=lsfg_realloc \
        -Dposix_memalign=lsfg_posix_memalign -Daligned_alloc=lsfg_aligned_alloc -Dmemalign=lsfg_memalign "$1" -o "$B/h.o"
    g++ -O2 -std=c++17 "$HERE/arena_trace/replay.cpp" "$B/h.o" -o "$2"
}
build "$HERE/../heap.cpp" "$B/new"
OLD=0
if git -C "$HERE" show 4b7f634:native/m3b3/heap.cpp > "$B/old.cpp" 2>/dev/null; then build "$B/old.cpp" "$B/old"; OLD=1
else echo "NOTE: the old heap.cpp (4b7f634) is not reachable: its check is skipped"; fi
trace() { # <name> <spv> -> $B/<name>.bin
    python3 -I "$HERE/arena_trace/reflect.py" "$2" > "$B/$1.lay"
    RADV_FORCE_FAMILY=$FAM MESA_SHADER_CACHE_DISABLE=true VK_ICD_FILENAMES="$ICD" MTRACE_OUT="$B/$1.bin" \
        LD_PRELOAD="$B/mtrace.so" "$B/rcomp" "$2" "$B/$1.lay" 2>&1 | grep -v "pci bus info" | tail -1
}
SH=(); for k in exp grain hal dofa dofp dofg dofz rcas hist; do
    glslangValidator -V --target-env vulkan1.1 -o "$B/$k.spv" "$HERE/../fsr4/f4_$k.comp" >/dev/null
    trace "$k" "$B/$k.spv"; SH+=("$B/$k.bin"); done
chain() { # <jobs dir> <chain> <prefix> -> appends to the array named by $4
    local -n out=$4
    while read -r nm spv; do nm=${nm%_$2_f0}; trace "$3_$nm" "$RUN14/$1/$spv"; out+=("$B/$3_$nm.bin")
    done < <(grep "^run .*_$2_f0 " "$RUN14/$1/jobs.txt" | cut -d' ' -f2,4)
}
SOL=(); chain "$STU" S3_stu4 sol SOL
FUL=(); chain "$TEA" P5h_4 ful FUL
echo "traced as $FAM: ${#SH[@]} shared, ${#SOL[@]} SOLIZ (S3_stu4), ${#FUL[@]} FULL (P5h_4) kernels"
ORDER=("${SH[@]}" "${SOL[@]}"); for i in 1 2 3; do ORDER+=("${FUL[@]}" "${SOL[@]}"); done
fails=0
fail() { echo "FAIL: $*"; fails=$((fails + 1)); }
field() { sed -n "s/.* $2=\([-0-9]*\).*/\1/p" <<<"$1"; }
# per-compile peaks (host asks) for the report
n=$("$B/new" 80+32 "${ORDER[@]}") || fail "replay 80+32: contents lost"
grep "^R " <<<"$n" | awk '{split($3,a,"=");split($4,b,"=");split($5,c,"=");split($6,d,"=");split($7,e,"=");
    if (!($2 in s)) { s[$2]=1; printf "  %-14s asked %6d KiB, this compile %6d KiB, high water %6d KiB, misses %s, extensions %s\n", $2, substr(a[2],1), substr(b[2],1), substr(c[2],1), d[2], e[2] } }'
last=$(grep "^R " <<<"$n" | tail -1); first_round=$(grep "^R " <<<"$n" | sed -n "$(( ${#SH[@]} + ${#SOL[@]} + ${#FUL[@]} ))p")
echo "after 3 round trips: $last"
# A. the old allocator (one 80 MiB bump arena) spills on this order, or the trace proves nothing for all28's exit
if [ $OLD = 1 ]; then
    o=$("$B/old" 60 "${ORDER[@]}"); om=$(field "$(grep "^R " <<<"$o" | tail -1)" misses)
    echo "old allocator, 60 MiB (the console's 80 at ~1.3x): $om requests without room by the end"
    [ "$om" -gt 0 ] || fail "trace not representative: the old allocator never spills on the switch order"
fi
# B. new allocator, 80+32 and the console's model 60+24: no miss, no extension, nothing lost, the walker clean
for m in 80+32 60+24; do
    x=$("$B/new" $m "${ORDER[@]}") || fail "replay $m: contents lost"
    while read -r r; do [ "$(field "$r" misses)" = 0 ] && [ "$(field "$r" ext_taken)" = 0 ] && [ "$(field "$r" walker)" = 0 ] ||
        fail "$m: $r"; done < <(grep "^R " <<<"$x")
done
# C. no drift: the high water after 3 round trips equals the one after the first FULL build (within 1 %)
h1=$(field "$first_round" high); h3=$(field "$last" high)
[ $((h3 * 100)) -le $((h1 * 101)) ] || fail "drift: high water $h1 KiB after the first switch, $h3 KiB after three round trips"
# D. per compile: each kernel's own footprint in the last round within 10 % + 2 MiB of its first (free-list scatter)
declare -A first lastk; while read -r _ nm a s _; do s=${s#scope_high=}
    if [ -z "${first[$nm]:-}" ]; then first[$nm]=$s; else lastk[$nm]=$s; fi; done < <(grep "^R " <<<"$n")
for nm in "${!lastk[@]}"; do f=${first[$nm]}; l=${lastk[$nm]}
    [ $((l * 100)) -le $((f * 110 + 204800)) ] || fail "$nm: this compile $f KiB the first time, $l KiB the last"; done
p9=$(grep "^R ful_p9.bin" <<<"$n" | sed 's/.*scope_high=\([0-9]*\).*/\1/' | tr '\n' ' ')
echo "P5h_4 p9 this compile, rounds 1-3: $p9 KiB"
if [ $fails -gt 0 ]; then echo "$fails switch trace checks FAILED"; exit 1; fi
echo "all switch trace checks passed"
