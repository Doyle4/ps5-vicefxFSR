#!/usr/bin/env python3
"""netlog_collect.py - the collector of the network log (native/one/netlog.h).

The loader payload on the console listens (port 9970, with /data/viceFx/ps5-fg-netlog) and streams the log files of
/data/viceFx/ps5-framegen-logs as they grow. This connects to it, keeps reconnecting, and appends each file's bytes to
ROOT/<date>/<file>.txt, so the last lines before a whole-console hang are on this machine.

  ROOT/<date>/<tag>.txt   a log file's bytes, each once ("---- netlog ..." lines mark a session, a file that started
                          over and bytes that never arrived)
  ROOT/<date>/netlog.txt  connections, sessions, bye, and "SILENT since": no record (not even the 1 s heartbeat) for
                          --silence seconds - the console's last sign of life is that time
  ROOT/<date>/hb.txt      every heartbeat with its arrival time
  ROOT/<date>/index.tsv   arrival time, session, tag, gen, offset, length of what was written (to order the files)
<date> is this machine's date when the session's hello arrives. The stream: "NL1 <tag> <gen> <off> <len>\\n" + bytes.

  python netlog_collect.py --host <console address> --root H:\\PS5\\tools\\fsr4-mvfg\\netlog
"""
import argparse
import os
import re
import socket
import sys
import time

TAG_RE = re.compile(r"^[a-z0-9-]{1,39}$")
MAX_LEN = 1 << 20
MAX_HEAD = 128
CONTROL = ("hello", "hb", "bye")


class ProtocolError(Exception):
    pass


def parse(buf):
    """complete records at the front of buf -> ([(tag, gen, off, data)], the rest)"""
    out = []
    pos = 0
    while True:
        nl = buf.find(b"\n", pos, pos + MAX_HEAD)
        if nl < 0:
            if len(buf) - pos >= MAX_HEAD:
                raise ProtocolError("no record header in %r" % bytes(buf[pos:pos + 40]))
            break
        parts = bytes(buf[pos:nl]).split(b" ")
        if len(parts) != 5 or parts[0] != b"NL1":
            raise ProtocolError("bad header %r" % bytes(buf[pos:nl]))
        try:
            tag = parts[1].decode("ascii")
            gen, off, ln = int(parts[2]), int(parts[3]), int(parts[4])
        except (UnicodeDecodeError, ValueError):
            raise ProtocolError("bad header %r" % bytes(buf[pos:nl]))
        if not TAG_RE.match(tag) or gen < 0 or off < 0 or not 0 <= ln <= MAX_LEN:
            raise ProtocolError("bad header %r" % bytes(buf[pos:nl]))
        if len(buf) < nl + 1 + ln:
            break
        out.append((tag, gen, off, bytes(buf[nl + 1:nl + 1 + ln])))
        pos = nl + 1 + ln
    return out, buf[pos:]


def stamp(t):
    lt = time.localtime(t)
    return time.strftime("%H:%M:%S", lt) + ".%03d" % int((t % 1) * 1000)


class Collector:
    """what has been written, per (session, tag, gen), so a resent backlog is written once"""

    def __init__(self, root, clock=time.time):
        self.root = root
        self.clock = clock
        self.session = None
        self.dirs = {}       # session -> its folder
        self.have = {}       # (session, tag, gen) -> bytes written
        self.gen = {}        # (session, tag) -> the gen last written
        self.ends_nl = {}    # (session, tag) -> the last byte written was a line end
        self.last_hb = ""
        self.last_rx = None
        self.pending = []    # events before the first hello: no folder yet

    def folder(self):
        d = self.dirs.get(self.session)
        if d is None:
            d = os.path.join(self.root, time.strftime("%Y-%m-%d", time.localtime(self.clock())))
            self.dirs[self.session] = d
        os.makedirs(d, exist_ok=True)
        return d

    def append(self, name, data):
        with open(os.path.join(self.folder(), name), "ab") as f:
            f.write(data)

    def event(self, text):
        line = "%s %s\n" % (stamp(self.clock()), text)
        sys.stdout.write(line)
        sys.stdout.flush()
        if self.session is None:
            self.pending.append(line)
        else:
            self.append("netlog.txt", line.encode("utf-8", "replace"))

    def line(self, key, text):
        """a marker line in a file, on a line of its own"""
        lead = b"" if self.ends_nl.get(key, True) else b"\n"
        self.append(key[1] + ".txt", lead + ("---- netlog: %s ----\n" % text).encode())
        self.ends_nl[key] = True

    def record(self, tag, gen, off, data):
        now = self.clock()
        self.last_rx = now
        if tag == "hello":
            text = data.decode("ascii", "replace").strip()
            m = re.match(r"session ([A-Za-z0-9-]{1,40}) ", text + " ")
            if not m:
                raise ProtocolError("hello without a session: %r" % text[:80])
            new = m.group(1) != self.session
            self.session = m.group(1)
            if self.pending:
                self.append("netlog.txt", "".join(self.pending).encode("utf-8", "replace"))
                self.pending = []
            self.event("hello: %s%s" % (text[:300], "" if new else " (the same session: what is here is kept)"))
            return None
        if self.session is None:
            raise ProtocolError("%s before hello" % tag)
        if tag == "hb":
            self.last_hb = data.decode("ascii", "replace").strip()
            self.append("hb.txt", ("%s %s\n" % (stamp(now), self.last_hb)).encode())
            return None
        if tag == "bye":
            self.event("bye: the payload ended its log (the game closed or it exits)")
            return "bye"
        key = (self.session, tag)
        gkey = (self.session, tag, gen)
        if key not in self.gen:
            self.line(key, "session %s, %s (first bytes at %s, gen %d offset %d)" % (self.session, tag, stamp(now), gen, off))
            self.gen[key] = gen
        elif gen != self.gen[key]:
            if gen < self.gen[key]:
                return None  # an older generation resent after a reconnect: written already
            self.line(key, "%s started over at %s (gen %d: truncated, replaced or rewritten on the console)" % (tag, stamp(now), gen))
            self.gen[key] = gen
        have = self.have.get(gkey)
        if have is None:
            have = off  # a generation's first bytes: from where the session or the generation starts
        if off > have:
            self.line(key, "%d bytes never arrived (offset %d..%d)" % (off - have, have, off))
            have = off
        end = off + len(data)
        if end <= have and len(data) > 0:
            return None
        new = data[have - off:]
        if new or len(data) == 0:
            self.append(tag + ".txt", new)
            if new:
                self.ends_nl[key] = new.endswith(b"\n")
            self.append("index.tsv", ("%s\t%s\t%s\t%d\t%d\t%d\n" % (stamp(now), self.session, tag, gen, have, len(new))).encode())
        self.have[gkey] = max(end, have)
        return None


def run(args):
    c = Collector(args.root)
    waiting_said = False
    start = time.time()
    while True:
        if args.max_seconds and time.time() - start > args.max_seconds:
            return 0
        try:
            s = socket.create_connection((args.host, args.port), timeout=2.0)
        except OSError as e:
            if not waiting_said:
                print("%s waiting for the console at %s:%d (%s)" % (stamp(time.time()), args.host, args.port, e), flush=True)
                waiting_said = True
            time.sleep(args.retry)
            continue
        waiting_said = False
        s.settimeout(0.25)
        c.last_rx = time.time()
        c.event("connected to %s:%d" % (args.host, args.port))
        buf = bytearray()
        why = None
        silent_said = False
        while why is None:
            try:
                b = s.recv(65536)
                if not b:
                    why = "closed by the console"
                    break
                buf += b
                recs, rest = parse(buf)
                buf = bytearray(rest)
                for r in recs:
                    if c.record(*r) == "bye":
                        why = "bye"
                silent_said = False
            except socket.timeout:
                if not silent_said and time.time() - c.last_rx > args.silence:
                    c.event("SILENT since %s (%.1f s, no record, not even the heartbeat) - the last heartbeat: %s"
                            % (stamp(c.last_rx), time.time() - c.last_rx, c.last_hb or "none"))
                    silent_said = True
                    why = "silent"
            except ProtocolError as e:
                c.event("protocol error: %s - reconnecting" % e)
                why = "protocol"
            except OSError as e:
                why = "connection lost (%s)" % e
        s.close()
        if why == "bye" and args.exit_on_bye:
            return 0
        if why != "silent":
            c.event("disconnected: %s" % why)
        time.sleep(args.retry)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--host", required=True, help="the console's address")
    ap.add_argument("--port", type=int, default=9970)
    ap.add_argument("--root", required=True, help="the folder the dated folders go in")
    ap.add_argument("--retry", type=float, default=2.0, help="seconds between connection tries")
    ap.add_argument("--silence", type=float, default=3.0, help="seconds without a record that count as silent")
    ap.add_argument("--exit-on-bye", action="store_true", help="end after the payload's bye (tests)")
    ap.add_argument("--max-seconds", type=float, default=0, help="end after this long (tests)")
    args = ap.parse_args(argv)
    try:
        return run(args)
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    sys.exit(main())
