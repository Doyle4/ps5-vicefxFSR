#!/bin/bash
# Host test of the lighting switch's step 1 (tc_switch.h: the read-only look on a fake store) and of gen_tc_table_h.py
# (a synthetic .tctg -> the header, the empty header, the tables it refuses), under ASan + UBSan:
#   bash native/m3b3/tests/run_tc_switch_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GEN="$HERE/../gen_tc_table_h.py"
CXX=${CXX:-g++}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
FLAGS="-std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
# a synthetic table (no game data): cycles first seen 0x22, 0x11, 0x33; vars 3, 50, 1406
python3 -I - "$B" <<'EOF'
import struct, sys
b = sys.argv[1]
def table(entries, magic=b"TCTG", ver=1, label=b"synthetic"):
    h = magic + struct.pack("<III", ver, len(entries), 0x65d9a20) + label.ljust(32, b"\0")
    return h + b"".join(struct.pack("<IIHBBHH", *e) for e in entries)
E = [(0x22, 0xAAAA0003, 3, 0, 0, 0x1001, 0x2001), (0x11, 0xAAAA0050, 50, 0, 1, 0x1002, 0x2002),
     (0x22, 0xAAAA0003, 3, 1, 2, 0x1003, 0x2003), (0x11, 0xAAAA0050, 50, 1, 3, 0x1004, 0x2004),
     (0x33, 0xAAAA0003, 3, 0, 4, 0x1005, 0x2005), (0x22, 0xAAAA0050, 50, 1, 5, 0x1006, 0x2006),
     (0x33, 0xAAAA1406, 1406, 1, 12, 0x3c00, 0x3800)]
open(b + "/ok.tctg", "wb").write(table(E))
open(b + "/magic.tctg", "wb").write(table(E, magic=b"TCTX"))
open(b + "/short.tctg", "wb").write(table(E)[:-1])
open(b + "/var.tctg", "wb").write(table(E + [(0x11, 0xAAAA1407, 1407, 0, 0, 1, 2)]))
open(b + "/region.tctg", "wb").write(table(E + [(0x11, 0xAAAA0050, 50, 2, 0, 1, 2)]))
open(b + "/sample.tctg", "wb").write(table(E + [(0x11, 0xAAAA0050, 50, 0, 13, 1, 2)]))
open(b + "/same.tctg", "wb").write(table(E + [(0x11, 0xAAAA0050, 50, 0, 6, 7, 7)]))
open(b + "/twohash.tctg", "wb").write(table(E + [(0x11, 0xBBBB0050, 50, 0, 7, 1, 2)]))
open(b + "/cycles.tctg", "wb").write(table([(0x1000 + i, 0xAAAA0003, 3, 0, 0, 1, 2) for i in range(65)]))
EOF
for bad in magic short var region sample same twohash cycles; do
  if python3 -I "$GEN" "$B/$bad.tctg" "$B/bad.h" > /dev/null 2>&1; then echo "FAIL: gen_tc_table_h.py took $bad.tctg"; exit 1; fi
done
echo "gen_tc_table_h.py refused 8 bad tables"
"$CXX" $FLAGS -o "$B/t0" "$HERE/tc_switch_test.cpp" && "$B/t0"
mkdir -p "$B/gen" "$B/empty"
python3 -I "$GEN" "$B/ok.tctg" "$B/gen/tc_table_data.h"
"$CXX" $FLAGS -DTC_GEN -I"$B/gen" -o "$B/t1" "$HERE/tc_switch_test.cpp" && "$B/t1"
python3 -I "$GEN" "" "$B/empty/tc_table_data.h"
"$CXX" $FLAGS -DTC_EMPTY -I"$B/empty" -o "$B/t2" "$HERE/tc_switch_test.cpp" && "$B/t2"
