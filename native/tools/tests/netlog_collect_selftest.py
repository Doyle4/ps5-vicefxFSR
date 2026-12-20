#!/usr/bin/env python3
"""Self-test of native/tools/netlog_collect.py: the record parser (split anywhere, bad headers, unsafe tags), the
collector's bookkeeping (a resent backlog written once, overlaps, gaps, a file that started over, an older generation,
data before hello), then run() against a fake console that goes silent (SILENT logged, reconnected) and says bye.
  python3 netlog_collect_selftest.py
  python3 netlog_collect_selftest.py --e2e OUT SERVE_LOG   (run_netlog_test.sh: the files netlog_test serve sent)"""
import glob
import os
import socket
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import netlog_collect as nc  # noqa: E402

FAILS = []
CHECKS = [0]


def check(cond, what):
    CHECKS[0] += 1
    if not cond:
        FAILS.append(what)
        print("FAIL:", what)


def rec(tag, gen, off, data):
    return b"NL1 %s %d %d %d\n" % (tag.encode(), gen, off, len(data)) + data


def read(d, name):
    p = os.path.join(d, name)
    return open(p, "rb").read() if os.path.exists(p) else b""


def body(b):
    """a file's bytes without the collector's marker lines"""
    return b"".join(l for l in b.splitlines(True) if not l.startswith(b"---- netlog"))


def test_parse():
    stream = rec("hello", 0, 0, b"session 1-2 port 9970 files a\n") + rec("ps5-a", 0, 5, b"xyz\n") + rec("hb", 0, 0, b"t 1\n")
    for step in (1, 3, 7, len(stream)):
        buf = bytearray()
        got = []
        for i in range(0, len(stream), step):
            buf += stream[i:i + step]
            r, buf = nc.parse(buf)
            got += r
        check(len(got) == 3 and got[1] == ("ps5-a", 0, 5, b"xyz\n") and len(buf) == 0, "parse split by %d" % step)
    r, rest = nc.parse(bytearray(rec("ps5-a", 0, 0, b"12345")[:-2]))
    check(r == [] and len(rest) > 0, "a record not whole yet waits")
    for bad in (b"NL2 a 0 0 1\nx", b"NL1 ../evil 0 0 1\nx", b"NL1 A 0 0 1\nx", b"NL1 a 0 0 %d\n" % (nc.MAX_LEN + 1),
                b"NL1 a -1 0 1\nx", b"NL1 a 0 0\nx", b"x" * 200):
        try:
            nc.parse(bytearray(bad))
            check(False, "bad header accepted: %r" % bad[:30])
        except nc.ProtocolError:
            check(True, "")


def test_collector():
    with tempfile.TemporaryDirectory() as root:
        c = nc.Collector(root)
        try:
            c.record("ps5-a", 0, 0, b"x")
            check(False, "data before hello accepted")
        except nc.ProtocolError:
            check(True, "")
        c.record("hello", 0, 0, b"session 77-5 port 9970 files ps5-a\n")
        d = glob.glob(os.path.join(root, "*"))[0]
        c.record("ps5-a", 0, 100, b"abc\n")
        c.record("ps5-a", 0, 100, b"abc\n")            # resent after a reconnect
        c.record("ps5-a", 0, 102, b"c\nde\n")          # overlapping
        check(body(read(d, "ps5-a.txt")) == b"abc\nde\n", "written once: %r" % read(d, "ps5-a.txt"))
        c.record("ps5-a", 0, 110, b"fg\n")             # 3 bytes missing
        check(b"3 bytes never arrived (offset 107..110)" in read(d, "ps5-a.txt"), "a gap marked")
        c.record("ps5-a", 1, 0, b"part")               # truncated on the console
        c.record("ps5-a", 0, 113, b"old gen\n")        # the older generation again: dropped
        c.record("ps5-a", 1, 4, b"ial\n")
        a = read(d, "ps5-a.txt")
        check(b"started over" in a and body(a).endswith(b"fg\npartial\n") and b"old gen" not in a, "a new gen: %r" % a)
        check(a.startswith(b"---- netlog: session 77-5, ps5-a"), "the session marked")
        c.record("ps5-s", 1, 0, b"3")                  # a step marker, no line end
        c.record("ps5-s", 2, 0, b"4")
        s = read(d, "ps5-s.txt")
        check(body(s).replace(b"\n", b"") == b"34" and b"3\n---- netlog: ps5-s started over" in s, "markers on own lines: %r" % s)
        c.record("hb", 0, 0, b"t 5000 ms | game alive\n")
        check(b"t 5000 ms | game alive" in read(d, "hb.txt") and c.last_hb.startswith("t 5000"), "hb kept")
        check(c.record("bye", 0, 0, b"bye\n") == "bye" and b"bye" in read(d, "netlog.txt"), "bye")
        check(len(read(d, "index.tsv").splitlines()) >= 6, "index lines")
        # a new session (the payload sent again): its own markers, its own offsets
        c.record("hello", 0, 0, b"session 78-9 port 9970 files ps5-a\n")
        c.record("ps5-a", 0, 0, b"second\n")
        check(body(read(d, "ps5-a.txt")).endswith(b"partial\nsecond\n") and b"session 78-9, ps5-a" in read(d, "ps5-a.txt"),
              "a second session appended")


def test_run_silence():
    """a console that sends hello and one hb, then nothing (hung): SILENT, a reconnect, then bye"""
    ls = socket.socket()
    ls.bind(("127.0.0.1", 0))
    ls.listen(2)
    port = ls.getsockname()[1]
    held = []

    def console():
        a, _ = ls.accept()
        a.sendall(rec("hello", 0, 0, b"session 9-1 port 1 files ps5-w\n") + rec("ps5-w", 0, 0, b"last line\n") +
                  rec("hb", 0, 0, b"t 777 ms | game alive\n"))
        held.append(a)  # open, silent
        b, _ = ls.accept()
        b.sendall(rec("hello", 0, 0, b"session 9-1 port 1 files ps5-w\n") + rec("ps5-w", 0, 0, b"last line\nmore\n") +
                  rec("bye", 0, 0, b"bye\n"))
        b.close()

    t = threading.Thread(target=console, daemon=True)
    t.start()
    with tempfile.TemporaryDirectory() as root:
        t0 = time.time()
        rc = nc.main(["--host", "127.0.0.1", "--port", str(port), "--root", root, "--retry", "0.1", "--silence", "0.6",
                      "--exit-on-bye", "--max-seconds", "10"])
        d = glob.glob(os.path.join(root, "*"))[0]
        log = read(d, "netlog.txt")
        check(rc == 0 and time.time() - t0 < 8, "ended on bye")
        check(b"SILENT since" in log and b"t 777 ms | game alive" in log, "silence logged with the last hb: %r" % log)
        check(log.count(b"connected to") == 2, "reconnected after the silence")
        check(body(read(d, "ps5-w.txt")) == b"last line\nmore\n", "the resent backlog once: %r" % read(d, "ps5-w.txt"))
    for a in held:
        a.close()
    ls.close()


def e2e(out, serve_log):
    """the files netlog_test serve wrote, as the collector got them"""
    days = glob.glob(os.path.join(out, "*"))
    check(len(days) == 1, "one dated folder: %s" % days)
    d = days[0]
    a = body(read(d, "ps5-a.txt"))
    check(a == b"".join(b"a line %03d\n" % i for i in range(300)), "ps5-a whole and once (%d bytes)" % len(a))
    braw = read(d, "ps5-b.txt")
    b = body(braw)
    want = b"".join(b"b %03d\n" % i for i in range(100)) + b"".join(b"b %03d\n" % i for i in range(200, 300))
    check(b == want and b"started over" in braw and b"old session" not in braw, "ps5-b: its session, then gen 1")
    s = body(read(d, "ps5-step.txt"))
    check(s.endswith(b"5") and s.startswith(b"0"), "the step marker's last value: %r" % s[-20:])
    log = read(d, "netlog.txt")
    check(log.count(b"connected to") >= 2 and b"bye" in log, "a reconnect and bye: %r" % log[-300:])
    notes = body(read(d, "ps5-netlog.txt"))
    check(b"collector 2 connected" in notes and b"the end (the game closed)" in notes, "the payload's notes")
    check(len(read(d, "hb.txt").splitlines()) >= 1, "heartbeats")
    check(b"done, 2 connections" in open(serve_log, "rb").read(), "serve: 2 connections")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--e2e":
        e2e(sys.argv[2], sys.argv[3])
        name = "netlog end to end"
    else:
        test_parse()
        test_collector()
        test_run_silence()
        name = "netlog_collect"
    print("%s: %d checks, %d failed" % (name, CHECKS[0], len(FAILS)))
    sys.exit(1 if FAILS else 0)
