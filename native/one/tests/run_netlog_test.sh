#!/bin/bash
# Host test of the network log: the payload side (native/one/netlog.h, tests/netlog_test.c: file passes, the tclight
# window, a dropped collector, the address filter, the threads over loopback), the collector's own checks
# (native/tools/tests/netlog_collect_selftest.py), then both ends together: netlog_test serve streams files that grow,
# get truncated and a collector that is dropped once, into native/tools/netlog_collect.py, and every file must arrive
# whole and once. Needs gcc or clang and python3.
#   bash native/one/tests/run_netlog_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOOLS="$HERE/../../tools"
CC=${CC:-cc}
B=$(mktemp -d); trap 'kill ${SP:-} 2>/dev/null || true; rm -rf "$B"' EXIT
"$CC" -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -Wno-format-truncation -fsanitize=address,undefined -pthread \
  -o "$B/netlog_test" "$HERE/netlog_test.c"
"$B/netlog_test"
python3 -I "$TOOLS/tests/netlog_collect_selftest.py"
# end to end: a payload on a free port, the collector until bye
mkdir -p "$B/src" "$B/out"
"$B/netlog_test" serve "$B/src" 0 >"$B/serve.txt" 2>&1 &
SP=$!
PORT=""
for _ in $(seq 1 100); do
  PORT=$(sed -n 's/.*collector on port \([0-9]*\).*/\1/p' "$B/serve.txt" | head -1)
  [ -n "$PORT" ] && break
  sleep 0.05
done
[ -n "$PORT" ] || { echo "FAIL: the serve payload did not start"; cat "$B/serve.txt"; exit 1; }
timeout 30 python3 -I "$TOOLS/netlog_collect.py" --host 127.0.0.1 --port "$PORT" --root "$B/out" --retry 0.1 \
  --exit-on-bye >"$B/collect.txt" 2>&1 || { echo "FAIL: the collector"; cat "$B/collect.txt"; exit 1; }
wait "$SP"; SP=""
python3 -I "$TOOLS/tests/netlog_collect_selftest.py" --e2e "$B/out" "$B/serve.txt"
