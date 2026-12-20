#!/bin/bash
# heap.cpp's compile arena against REAL compiles (2026-12-17, the rcas compile OOM; THIET-KE-ARENA-TLSF-1217.md 5):
# host Mesa's RADV/ACO compiles FSR4's kernels for a GFX1013 null device (no GPU needed), an LD_PRELOAD tracer records
# every malloc / free of each vkCreateComputePipelines, and arena_trace/replay.cpp runs the traces through heap.cpp - the
# new one and the old one (all-1214 4b7f634, from git) - in the console's order. The console's Mesa port uses ~1.3x what
# host Mesa 25 does (all28's rcas cut ~70 MiB there, 53 here), so "60+24" models the console's 80+32 MiB.
# Needs WSL / Linux with mesa-vulkan-drivers (RADV), libvulkan-dev, glslangValidator and python3; skips without them.
#   bash native/m3b3/tests/run_arena_trace.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ICD=/usr/share/vulkan/icd.d/radeon_icd.json
if [ ! -f "$ICD" ] || ! command -v glslangValidator >/dev/null || [ ! -f /usr/include/vulkan/vulkan.h ]; then
    echo "SKIP: needs RADV ($ICD), glslangValidator and vulkan headers"; exit 0
fi
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
gcc -O2 -shared -fPIC -o "$B/mtrace.so" "$HERE/arena_trace/mtrace.c"
gcc -O2 -o "$B/rcomp" "$HERE/arena_trace/rcomp.c" -lvulkan -ldl
build() { # heap.cpp -> replay binary
    g++ -O2 -std=c++17 -c -DLSFG_HEAP_TEST -Dmalloc=lsfg_malloc -Dfree=lsfg_free -Dcalloc=lsfg_calloc -Drealloc=lsfg_realloc \
        -Dposix_memalign=lsfg_posix_memalign -Daligned_alloc=lsfg_aligned_alloc -Dmemalign=lsfg_memalign "$1" -o "$B/h.o"
    g++ -O2 -std=c++17 "$HERE/arena_trace/replay.cpp" "$B/h.o" -o "$2"
}
build "$HERE/../heap.cpp" "$B/new"
OLD=0
if git -C "$HERE" show 4b7f634:native/m3b3/heap.cpp > "$B/old.cpp" 2>/dev/null ||
   { command -v git.exe >/dev/null && git.exe -C "$(wslpath -w "$HERE")" show 4b7f634:native/m3b3/heap.cpp > "$B/old.cpp" 2>/dev/null; }; then
    build "$B/old.cpp" "$B/old"; OLD=1
else
    echo "NOTE: the old heap.cpp (4b7f634) is not reachable from here: its checks are skipped"
fi
# Step B (THIET-KE-DOF-B-1217.md 10): the depth of field's four kernels compile before rcas, in the same arena
for k in exp grain hal dofa dofp dofg dofz rcas hist; do
    glslangValidator -V --target-env vulkan1.1 -o "$B/$k.spv" "$HERE/../fsr4/f4_$k.comp" >/dev/null
    python3 -I "$HERE/arena_trace/reflect.py" "$B/$k.spv" > "$B/$k.lay"
    RADV_FORCE_FAMILY=gfx1013 MESA_SHADER_CACHE_DISABLE=true VK_ICD_FILENAMES="$ICD" MTRACE_OUT="$B/$k.bin" \
        LD_PRELOAD="$B/mtrace.so" "$B/rcomp" "$B/$k.spv" "$B/$k.lay" 2>&1 | grep -v "pci bus info" | tail -1
done
ORDER=("$B/exp.bin" "$B/grain.bin" "$B/hal.bin" "$B/dofa.bin" "$B/dofp.bin" "$B/dofg.bin" "$B/dofz.bin" "$B/rcas.bin" "$B/hist.bin")
fails=0
fail() { echo "FAIL: $*"; fails=$((fails + 1)); }
field() { sed -n "s/.* $2=\([-0-9]*\).*/\1/p" <<<"$1"; }
rline() { grep "^R $2 " <<<"$1" | tail -1; }
# A. the old allocator on the console's model (one 60 MiB region) must spill, or the trace proves nothing
if [ $OLD = 1 ]; then
    o60=$("$B/old" 60 "${ORDER[@]}"); r=$(rline "$o60" rcas.bin)
    [ "$(field "$r" misses)" -gt 0 ] || fail "trace not representative: the old allocator fits rcas in 60 MiB ($r)"
    o80=$("$B/old" 80 "${ORDER[@]}"); old_cut=$(field "$(rline "$o80" rcas.bin)" high)
    echo "old allocator: rcas cut $old_cut KiB of 80 MiB; in 60 MiB it sends $(field "$r" misses) requests to the game's heap"
fi
# B. new, 80 MiB alone: no miss, no extension, high <= 1.30x the asked peak + 1 MiB (and <= 0.85x the old cut)
n80=$("$B/new" 80 "${ORDER[@]}") || fail "replay 80: contents lost"; r=$(rline "$n80" rcas.bin)
asked=$(field "$r" asked); high=$(field "$r" scope_high)
echo "new allocator: rcas asked $asked KiB at most, its compile's high $high KiB"
for t in exp grain hal dofa dofp dofg dofz rcas hist; do x=$(rline "$n80" $t.bin); [ "$(field "$x" misses)" = 0 ] && [ "$(field "$x" ext_taken)" = 0 ] &&
    [ "$(field "$x" walker)" = 0 ] || fail "80 MiB: $x"; done
[ $((high * 100)) -le $((asked * 130 + 102400)) ] || fail "80 MiB: high $high KiB over 1.30x the asked $asked KiB"
[ $OLD = 0 ] || [ $((high * 100)) -le $((old_cut * 85)) ] || fail "80 MiB: high $high KiB not under 0.85x the old cut $old_cut"
# B2. Step B: each DOF kernel asks less than hal (and under 40 MiB); rcas within 2 % of what it asks now (47 801 KiB
#     before the lens bits; LENSFX, THIET-KE-LENSFX-1217.md 9: RCAS_ASKED at each of its shader commits); the high water
#     after the whole order is the one after rcas (a small kernel never raises it)
RCAS_ASKED=51304 # pcint-1217 (FILM3 + LENSFX): 49 223. LENSFX 1: 48 166 (the UBO's two vec4 and the early out); 2: 48 298 (the two vignettes);
                 # 3: 48 548 (barrel, aberration, radial blur); int-1218 a0f6372: 49 366 (its compile's high 53 022);
                 # + Halation Wrap (wrap-1218): 51 066 (high 54 818: + 1 796 KiB; hal 6 922 -> 7 619);
                 # + W1 / W2 (COST-WRAP-EV-1219.md): 51 304 (high 55 068; hal 7 706)
hal_asked=$(field "$(rline "$n80" hal.bin)" asked)
for t in dofa dofp dofg dofz; do a=$(field "$(rline "$n80" $t.bin)" asked)
    echo "  $t asked $a KiB (hal $hal_asked)"
    [ "$a" -lt "$hal_asked" ] && [ "$a" -lt 40960 ] || fail "$t asked $a KiB: not under hal's $hal_asked or over 40 MiB"; done
[ $((asked * 100)) -le $((RCAS_ASKED * 102)) ] || fail "rcas asked $asked KiB: over $RCAS_ASKED + 2 %"
hw_rcas=$(field "$(rline "$n80" rcas.bin)" high); hw_end=$(field "$(rline "$n80" hist.bin)" high)
[ "$hw_end" = "$hw_rcas" ] || fail "the high water after the order ($hw_end KiB) is not rcas's ($hw_rcas KiB)"
# C. the console's model, 60+24 MiB: no miss, no extension
n=$("$B/new" 60+24 "${ORDER[@]}") || fail "replay 60+24: contents lost"
for t in dofa dofp dofg dofz rcas; do r=$(rline "$n" $t.bin)
    [ "$(field "$r" misses)" = 0 ] && [ "$(field "$r" ext_taken)" = 0 ] || fail "60+24 MiB: $r"; done
# D. tight, 32 MiB: extensions, no miss, nothing lost, the walker clean
n=$("$B/new" 32 "${ORDER[@]}") || fail "replay 32: contents lost"; r=$(rline "$n" rcas.bin)
[ "$(field "$r" misses)" = 0 ] && [ "$(field "$r" ext_taken)" -gt 0 ] && [ "$(field "$r" walker)" = 0 ] || fail "32 MiB: $r"
echo "32 MiB: rcas took $(field "$r" ext_taken) extensions, none to the game's heap"
# E. drift: rcas three times - the third compile's high equals the second's (within 1 %)
n=$("$B/new" 80+32 "$B/rcas.bin" "$B/rcas.bin" "$B/rcas.bin") || fail "replay x3: contents lost"
h2=$(grep "^R rcas.bin" <<<"$n" | sed -n 2p); h3=$(grep "^R rcas.bin" <<<"$n" | sed -n 3p)
a=$(field "$h2" scope_high); b=$(field "$h3" scope_high)
[ $((b * 100)) -le $((a * 101)) ] && [ "$(field "$h3" misses)" = 0 ] || fail "drift: $a -> $b KiB"
# F. Frame gen first: 76 small compiles, then rcas - its high within 2 % of a fresh arena's, no miss
SM=(); for i in $(seq 19); do SM+=("$B/exp.bin" "$B/grain.bin" "$B/hal.bin" "$B/hist.bin"); done
n=$("$B/new" 80+32 "${SM[@]}" "$B/rcas.bin") || fail "replay FG-first: contents lost"; r=$(rline "$n" rcas.bin)
f=$(field "$r" scope_high)
[ $((f * 100)) -le $((high * 102)) ] && [ "$(field "$r" misses)" = 0 ] || fail "after 76 compiles rcas's high is $f KiB (fresh $high)"
if [ $fails -gt 0 ]; then echo "$fails arena trace checks FAILED"; exit 1; fi
echo "all arena trace checks passed"
