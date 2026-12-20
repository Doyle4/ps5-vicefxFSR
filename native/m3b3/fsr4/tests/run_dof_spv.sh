#!/bin/bash
# Step B, the depth of field: the kernels' SPIR-V as the build makes them (glslangValidator -V, vulkan 1.1, spirv-val),
# each against its budget (THIET-KE-DOF-B-1217.md 10: the compile arena is shared with rcas, which asks ~82 MiB of 112).
#   bash native/m3b3/fsr4/tests/run_dof_spv.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
F="$HERE/.."
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
fails=0
budget() { # kernel, most bytes
    glslangValidator -V --target-env vulkan1.1 -o "$B/$1.spv" "$F/$1.comp" > "$B/$1.log" || { cat "$B/$1.log"; fails=$((fails + 1)); return; }
    spirv-val --target-env vulkan1.1 "$B/$1.spv" || { fails=$((fails + 1)); return; }
    local n; n=$(stat -c %s "$B/$1.spv")
    if [ "$n" -gt "$2" ]; then echo "FAIL $1: $n bytes of SPIR-V, budget $2"; fails=$((fails + 1)); else echo "$1: $n bytes (budget $2)"; fi
}
budget f4_rcas 111964 # all38b measured (int-1218 fb06b93 was 344 over its sum); was 111620: 93 356 before Step B + 1 000 at the most; FILM3: + 248 (colour input) + 2 952 (mist);
                     # LENSFX (THIET-KE-LENSFX-1217.md 9): + 4 780 (UBO's two vec4 + early out, vignettes, barrel /
                     # aberration / radial blur); pcint-1217 holds both: 101 320; int-1218 + flicker 1b's per-frame
                     # pre-exposure (+ 620, as in all-1214): 101 940 (the arena: rcas asks 49 245 KiB, + 0.04 %)
                     # hdrsdr (the HDR trim, WF_HDRMATCH inline, its own vec4 at 224): + 1 212 = 103 152;
                     # Halation Wrap (wrap-1218, THIET-KE-LENSFX-1217.md 7): + 5 036 = 108 188; its cost trims W1 + W2
                     # (notes-2/COST-WRAP-EV-1219.md): + 768 = 108 956; O17 (ev-1218, the live exposure: evmul at 240,
                     # the early-out term, the last multiply): + 400; G1 (the film's effects with the film OFF,
                     # THIET-KE-FILMOFF-1218.md 4): + 428 = ~109 784 (all38);
                     # labgrain (THIET-KE-LABBAKE-1219.md): + 104 - 240 = ~109 648 (all38b);
                     # softlens (THIET-KE-SOFTLENS-1218.md 9): lens softness, k for it, its read: + 1 676
                     # measured on int-1218 fb06b93 (all38b, softlens + lensview): 111 964 - the int-1218 base was
                     # 110 288, not ~109 648 (cargloss + grainhl's terms merged after the sum above): + 344, no new pass
# the four DOF kernels: the design's byte budgets (16 / 8 / 16 / 16 KB) were a guess at glslang's unoptimised output;
# what counts is the arena (tests/run_arena_trace.sh: each asks 1.1-2.8 MiB, hal 5.4, rcas 46.7). Held here under 24 KB
# (12 KB the spread) and well under hal's 42 476 bytes
# dofedge (FABLE-DOFEDGE-DESIGN.md 8): D1's four sub-circles and class-pure mean (dofa 21 148 -> 25 696: glslang -V
# passes every argument and local through a variable; still a tenth of hal's arena) and D5's edge path, its depth
# window, matte and recombine (dofz 20 620 -> 35 184: the 4 x 4 depth window fetched once into four rows, the cost
# review's trim - about 0.5 ms less with in-focus foliage filling the frame for + 2.6 KB)
budget f4_dofa 28672
budget f4_dofp 12288
# dofmap 1 (FABLE-DOFMAP-DESIGN.md 3.4): the gather reads the lens's measured bokeh map (the header once a thread, the
# turn along the sample's field radius, one word of four bytes a sample, bilinear): dofg 19 540 -> 26 132 (+ 6 592: the
# design's 25 952 + the PC's "no turn at the very middle"), over 24 KB; 27 KB keeps it under dofa's class and far under
# hal's 61 844 (its arena stays 1.1-2.8 MiB). trioplan 5 (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 5.4): a round map
# (header word 10) skips the turn - about 20 of the map's 30 operations a sample; 26 132 -> about 26 548, budget kept
budget f4_dofg 27648
budget f4_dofz 36864
budget f4_pass 4096 # FILM-TAA (FABLE-FILM-TAA-DESIGN.md step 3): the TAA output into the mu-law copy, f4_hist's size class
budget f4_hal 65056 # the flare's mode 10 (THIET-KE-FLARE-1217.md 4) and FILM3's mist source (mode 9): 48 568 in pcint;
                    # int-1218 + flicker 1b's pre-exposure (+ 872) + fx3's streak grid, modes 11 and 12 (+ 9 160): 58 584
                    # (the arena: hal asks 6 922 KiB, under rcas's 49 245; each DOF kernel still under hal);
                    # Halation Wrap's mask, mode 13 (wrap-1218): + 2 764 = 61 348 (hal asks 7 619 KiB);
                    # W2 (COST-WRAP-EV-1219.md): + 496 = 61 844
                    # flareskip (perf 12-20): mode 10's skip by fx3's grid + the taps' weights from the plan:
                    # + 2 292 (61 972 -> 64 264 measured, glslang 15.1.0); was 62 764
# the block UBO as f4_rcas.comp reads it: its members' offsets rise (glslang refuses explicit offsets that overlap); the
# last but one is hdrsdr's trim, one vec4 at fsr4_f4.inc's F4_HM_AT, and the last O17's exposure, one float at F4_EV_AT
# = F4_HM_AT + 16, its 16 bytes ending at F4_UBO_BYTES - no byte of either is any other member's (LENSFX's fxa / fxb,
# the film / grain words)
if [ -f "$B/f4_rcas.spv" ]; then
    spirv-dis "$B/f4_rcas.spv" > "$B/f4_rcas.dis"
    hm_at=$(sed -n 's/^#define F4_HM_AT \([0-9]*\)u.*/\1/p' "$F/fsr4_f4.inc")
    ubo=$(sed -n 's/^#define F4_UBO_BYTES \([0-9]*\)u.*/\1/p' "$F/fsr4_f4.inc")
    ev_at=$(sed -n 's/^#define F4_EV_AT \([0-9]*\)u.*/\1/p' "$F/fsr4_f4.inc")
    hm_i=$(sed -n 's/.*OpMemberName %MLSR_Optimized_Constants \([0-9]*\) "hdrmatch".*/\1/p' "$B/f4_rcas.dis")
    ev_i=$(sed -n 's/.*OpMemberName %MLSR_Optimized_Constants \([0-9]*\) "evmul".*/\1/p' "$B/f4_rcas.dis")
    offs=$(sed -n 's/.*OpMemberDecorate %MLSR_Optimized_Constants \([0-9]*\) Offset \([0-9]*\).*/\1 \2/p' "$B/f4_rcas.dis" | sort -n)
    last=$(echo "$offs" | tail -1)
    last2=$(echo "$offs" | tail -2 | head -1)
    rising=$(echo "$offs" | awk 'NR > 1 && $2 <= p { bad = 1 } { p = $2 } END { print bad ? "no" : "yes" }')
    if [ -n "$hm_i" ] && [ -n "$ev_i" ] && [ "$last2" = "$hm_i $hm_at" ] && [ "$last" = "$ev_i $ev_at" ] &&
        [ "$rising" = yes ] && [ $((hm_at + 16)) -eq "$ev_at" ] && [ $((ev_at + 16)) -eq "$ubo" ]; then
        echo "f4_rcas UBO: $(echo "$offs" | wc -l) members, offsets rising; hdrmatch (member $hm_i) at $hm_at = F4_HM_AT, evmul (member $ev_i) the last at $ev_at..$((ubo - 1)) = F4_EV_AT, F4_UBO_BYTES $ubo"
    else
        echo "FAIL f4_rcas UBO: hdrmatch member '$hm_i', evmul member '$ev_i', last two '$last2' / '$last', rising $rising, F4_HM_AT '$hm_at', F4_EV_AT '$ev_at', F4_UBO_BYTES '$ubo'"
        fails=$((fails + 1))
    fi
fi
if [ $fails -gt 0 ]; then echo "$fails DOF SPIR-V checks FAILED"; exit 1; fi
echo "all DOF SPIR-V checks passed"
