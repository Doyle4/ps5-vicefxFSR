#!/bin/bash
# heap.cpp's host tests: large-block reuse (heap_reuse_test.cpp) and the F4t build's hold (heap_hold_test.cpp), each in
# its own process (the heap's state is global).
#   bash native/m3b3/tests/run_heap_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
"$CXX" -O1 -std=c++17 -c -Dmalloc=lsfg_malloc -Dfree=lsfg_free -Dcalloc=lsfg_calloc -Drealloc=lsfg_realloc \
    -Dposix_memalign=lsfg_posix_memalign -Daligned_alloc=lsfg_aligned_alloc -Dmemalign=lsfg_memalign \
    "$HERE/../heap.cpp" -o "$B/heap.o"
for t in heap_reuse_test heap_hold_test; do
    "$CXX" -O1 -std=c++17 "$HERE/$t.cpp" "$B/heap.o" -o "$B/$t"
    "$B/$t"
done
