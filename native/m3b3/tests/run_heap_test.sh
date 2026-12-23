#!/bin/bash
# heap.cpp's host tests, each in its own process (the heap's state is global): large-block reuse (heap_reuse_test.cpp),
# the F4t build's hold (heap_hold_test.cpp), and the compile arena (heap_arena_test.cpp: TLSF, extensions, stress; its
# hold case alone; "order": the direct chunks before the compiler stack's block, alone). heap.cpp is built with -DLSFG_HEAP_TEST (the arena's structure walker).
#   bash native/m3b3/tests/run_heap_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -O1 -std=c++17 -Wall -Wextra -c -DLSFG_HEAP_TEST -Dmalloc=lsfg_malloc -Dfree=lsfg_free -Dcalloc=lsfg_calloc \
    -Drealloc=lsfg_realloc -Dposix_memalign=lsfg_posix_memalign -Daligned_alloc=lsfg_aligned_alloc -Dmemalign=lsfg_memalign \
    "$HERE/../heap.cpp" -o "$B/heap.o"
for t in heap_reuse_test heap_hold_test heap_arena_test; do
    "$CXX" -O1 -std=c++17 -pthread "$HERE/$t.cpp" "$B/heap.o" -o "$B/$t"
    "$B/$t"
done
"$B/heap_arena_test" hold
"$B/heap_arena_test" order
# hotfix 3 (21 Dec): the compiler stack's block kept by a chunk of the request's own size - the console's replay, the
# kernel refusing, the 32 MiB cap, 4 MiB at least and 4 chunks at most
"$CXX" -O1 -std=c++17 -Wall -Wextra "$HERE/heap_spare_test.cpp" "$B/heap.o" -o "$B/heap_spare_test"
"$B/heap_spare_test"
"$B/heap_spare_test" refuse
"$B/heap_spare_test" cap
"$B/heap_spare_test" slots
# issue #12 (21 Dec, PS5 Pro 13.60): a Pro's pool gives the heap its first 224 MiB (heap_pool.h) - the fix, the console's
# log without it (the 80 MiB arena refused), the slice rule
"$CXX" -O1 -std=c++17 -Wall -Wextra "$HERE/heap_pro_pool_test.cpp" "$B/heap.o" -o "$B/heap_pro_pool_test"
"$B/heap_pro_pool_test"
"$B/heap_pro_pool_test" nofix
"$B/heap_pro_pool_test" slice
