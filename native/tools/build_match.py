"""Find the addresses of one game build again in another build of the same game (PC only, read-only).

The payload's addresses were read in the eboot of one version. This tool takes that eboot and the new one (both already
decrypted ELF files on this PC) and looks each address up again:

  code      the instructions around the site, with every operand that depends on where things lie wildcarded (rip-relative
            displacements, calls and jumps that leave the piece), must be found in EXACTLY ONE place of the new code
  data      every instruction of the old code that names the address is looked up as above; the operands of its new places
            must all name one and the same new address
  got / plt the import (NID, library, module) of the slot
  relro     a pointer table (vtable): by the code that names it, then its own slots are compared
  rodata    as data; with no code naming it, by its own bytes when they occur once in both files

What is not found, found twice, or voted for differently is printed as NOT FOUND with the reason and is never guessed.
The same file given twice must give every address back unchanged (--self-test does that and is the first thing to run).

usage: python -I build_match.py OLD.elf NEW.elf --addrs LIST [--out MAP.json] [--only REGEX] [--jobs N]
       python -I build_match.py OLD.elf OLD.elf --addrs LIST --self-test
LIST: a line an address, "name hex-va"; # starts a comment. VAs count from the image base (no 0x400000).
Needs capstone and numpy. Nothing of either file is printed beyond addresses and import names.
"""
import argparse
import bisect
import collections
import json
import multiprocessing
import re
import site
import struct
import sys

try:
    import numpy as np
except ModuleNotFoundError:  # python -I leaves the user's own packages out: only that folder is added back
    sys.path.append(site.getusersitepackages())
    import numpy as np
from capstone import CS_ARCH_X86, CS_MODE_64, Cs  # noqa: E402
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_REG_RIP  # noqa: E402


class Elf:
    """a decrypted eboot: load segments, function table (.eh_frame_hdr), imports, relative relocations"""

    def __init__(self, path):
        self.path = path
        self.d = open(path, "rb").read()
        d = self.d
        if d[:4] != b"\x7fELF":
            raise SystemExit(f"{path}: not an ELF file (still packed as a SELF? unwrap it first)")
        phoff, = struct.unpack_from("<Q", d, 0x20)
        n, = struct.unpack_from("<H", d, 0x38)
        self.ph = [struct.unpack_from("<IIQQQQQQ", d, phoff + 56 * i) for i in range(n)]
        # the relro segment (type 0x61000010) lies inside a PT_LOAD one here: looked at first
        self.load = sorted((p for p in self.ph if p[0] in (1, 0x61000010) and p[6]), key=lambda p: p[0] == 1)
        self.text = next(p for p in self.load if p[1] & 1)
        self.t0, self.t1 = self.text[3], self.text[3] + self.text[5]
        self.tb = d[self.text[2]:self.text[2] + self.text[5]]
        self.end = max(p[3] + p[6] for p in self.load if p[1] & 2)
        self._funcs()
        self._dynamic()

    def off(self, va, n=1):
        for t, f, off, v, p, fs, ms, al in self.load:
            if v <= va and va + n <= v + fs:
                return off + va - v
        return None

    def read(self, va, n):
        o = self.off(va, n)
        return None if o is None else self.d[o:o + n]

    def seg(self, va):
        for t, f, off, v, p, fs, ms, al in self.load:
            if v <= va < v + ms:
                if f & 1:
                    return "text"
                if t == 0x61000010:
                    return "relro"
                if not f & 2:
                    return "rodata"
                return "data" if va < v + fs else "bss"
        return None

    def _funcs(self):
        h = next(p for p in self.ph if p[0] == 0x6474E550)
        va, o = h[3], h[2]
        ver, e1, e2, e3 = self.d[o:o + 4]
        if (ver, e1, e2, e3) != (1, 0x1B, 0x03, 0x3B):
            raise SystemExit(f"{self.path}: .eh_frame_hdr has an encoding this tool does not know")
        cnt, = struct.unpack_from("<I", self.d, o + 8)
        a = np.frombuffer(self.d, "<i4", cnt * 2, o + 12).astype(np.int64) + va
        self.fstart = a[0::2]
        fde = a[1::2]
        size = np.zeros(cnt, np.int64)
        u = struct.Struct("<I")
        base_o = [self.off(int(x)) for x in (fde[0],)][0] - int(fde[0])
        for i, f in enumerate(fde.tolist()):
            size[i] = u.unpack_from(self.d, f + base_o + 12)[0]
        self.fend = self.fstart + size
        self._fs = self.fstart.tolist()

    def func(self, va, gap=False):
        """(start, end) of the function that holds va, or None"""
        i = bisect.bisect_right(self._fs, va) - 1
        if i < 0:
            return None
        if va < int(self.fend[i]):
            return self._fs[i], int(self.fend[i])
        if not gap or i + 1 >= len(self._fs) or not self.t0 <= va < self.t1:
            return None
        # code without an entry in the table (hand-written, or a leaf): the gap, less the filling before it
        lo, hi = int(self.fend[i]), self._fs[i + 1]
        b = self.read(lo, hi - lo)
        k = 0
        while k < len(b) and b[k] == 0xCC:
            k += 1
        return (lo + k, hi) if lo + k <= va < hi and hi - lo < 0x10000 else None

    def _dynamic(self):
        self.imports, self.rel = {}, {}
        self.gotname, self.namegot = {}, {}
        dyn = next((p for p in self.ph if p[0] == 2), None)
        if not dyn:
            return
        tags = []
        for i in range(dyn[5] // 16):
            t, v = struct.unpack_from("<QQ", self.d, dyn[2] + 16 * i)
            if not t:
                break
            tags.append((t, v))
        tag = dict(reversed(tags))

        def fo(x):
            return self.off(x) if self.off(x) is not None else x
        so, sy = fo(tag[5]), fo(tag[6])
        for start, size in ((tag.get(23), tag.get(2, 0)), (tag.get(7), tag.get(8, 0))):
            if start is None:
                continue
            r = np.frombuffer(self.d, "<u8", size // 8, fo(start)).reshape(-1, 3)
            info = r[:, 1]
            rel = r[(info & 0xFFFFFFFF) == 8]
            self.rel.update(zip(rel[:, 0].tolist(), rel[:, 2].tolist()))
            for off, inf, _ in r[(info >> np.uint64(32)) != 0].tolist():
                nm, = struct.unpack_from("<I", self.d, sy + 24 * (inf >> 32))
                e = self.d.index(b"\0", so + nm)
                s = self.d[so + nm:e].decode("latin-1")
                # the library / module ids after '#' are numbered per file: the NID alone names the import
                self.gotname[off] = s.split("#")[0]
                self.namegot.setdefault(s.split("#")[0], []).append(off)

    def plt_slot(self, va):
        """the GOT slot of an import stub (jmp [rip+d]) at va"""
        b = self.read(va, 6)
        if not b or b[:2] != b"\xff\x25":
            return None
        return va + 6 + struct.unpack("<i", b[2:])[0]


def spread(votes):
    return ", ".join(f"{k:#x} x{v}" for k, v in votes.most_common(4))


class Insn:
    __slots__ = ("va", "b", "mask", "tgt", "toff", "kind", "soft")


class Matcher:
    def __init__(self, old, new):
        self.o, self.n = old, new
        self.cs = Cs(CS_ARCH_X86, CS_MODE_64)
        self.cs.detail = True
        self._dis, self._site, self._alone, self._anch = {}, {}, {}, {}
        self.refs = None

    # ---------------------------------------------------------------- instructions
    def dis(self, img, lo, hi):
        """the instructions of [lo, hi): bytes, which bytes to wildcard, and what a relative operand names"""
        key = (img is self.o, lo, hi)
        if key in self._dis:
            return self._dis[key]
        out = []
        for i in self.cs.disasm(img.read(lo, hi - lo), lo):
            x = Insn()
            x.va, x.b, x.tgt, x.toff, x.kind = i.address, bytes(i.bytes), None, None, None
            m = bytearray(b"\1" * i.size)
            soft = bytearray(m)
            for op in i.operands:
                if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP:
                    x.tgt, x.toff, x.kind = i.address + i.size + op.mem.disp, i.disp_offset, "mem"
                    m[i.disp_offset:i.disp_offset + 4] = b"\0" * 4
                elif op.type == X86_OP_MEM and i.disp_size == 4:
                    soft[i.disp_offset:i.disp_offset + 4] = b"\0" * 4
                elif op.type == X86_OP_IMM and (i.group(1) or i.group(2)) and i.imm_size:  # jump, call
                    x.tgt, x.toff, x.kind = op.imm, i.imm_offset, "rel%d" % (8 * i.imm_size)
            x.mask = bytes(m)
            x.soft = bytes(a & b for a, b in zip(m, soft))
            out.append(x)
        self._dis[key] = out
        return out

    @staticmethod
    def pattern(ins, soft=False):
        """bytes + mask of a run of instructions; a jump that leaves the run is wildcarded (rel8 ones are kept)"""
        lo, hi = ins[0].va, ins[-1].va + len(ins[-1].b)
        b, m = bytearray(), bytearray()
        for x in ins:
            mk = bytearray(x.soft if soft else x.mask)
            if x.kind == "rel32" and not lo <= x.tgt < hi:
                mk[x.toff:x.toff + 4] = b"\0" * 4
            b += x.b
            m += mk
        return bytes(b), bytes(m)

    @staticmethod
    def find(img, pat, mask, limit=2, lo=None, hi=None):
        """every place (VA) of the masked bytes in the image's code (or only in [lo, hi) of it), at most `limit`; None =
        the fixed bytes are too common to look for"""
        a, k = np.frombuffer(pat, np.uint8), np.frombuffer(mask, np.uint8).astype(bool)
        runs, cur = [], 0
        for i, f in enumerate(list(k) + [False]):
            if f:
                cur += 1
            elif cur:
                runs.append((cur, i - cur))
                cur = 0
        runs = [r for r in sorted(runs, reverse=True) if r[0] >= 4][:4]
        if not runs:
            return None
        hay = img.tb
        lo = 0 if lo is None else max(lo - img.t0, 0)
        hi = len(hay) if hi is None else min(hi - img.t0, len(hay))
        # the anchor: of the longest fixed runs, the one a sample of the code holds least often
        n, s = min(runs, key=lambda r: (hay.count(pat[r[1]:r[1] + r[0]], 0x4000000, 0x4200000), -r[0]))
        anchor, out, p, tried = pat[s:s + n], [], lo - 1, 0
        while True:
            p = hay.find(anchor, p + 1, hi)
            if p < 0:
                return out
            q = p - s
            if q < 0 or q + len(pat) > len(hay):
                continue
            h = np.frombuffer(hay, np.uint8, len(pat), q)
            if (h[k] == a[k]).all():
                out.append(q + img.t0)
                if len(out) >= limit:
                    return out
            tried += 1
            if tried > 60000:
                return None

    def alone_at(self, pat, mask, old_at, far=False):
        """the one new place of a masked piece that lies at old_at: near its old place first (the code moved by less
        than 2 MiB between two updates), then proven alone in ALL code of both builds. None, reason when not."""
        near = 0x200000
        hit = self.find(self.n, pat, mask, 2, old_at - near, old_at + near)
        if hit == [] and far:
            hit = self.find(self.n, pat, mask)
        if hit is None or len(hit) > 1:
            return None, "many"
        if not hit:
            return None, "none"
        if self.find(self.o, pat, mask) != [old_at] or self.find(self.n, pat, mask) != hit:
            return None, "many"
        return hit[0], ""

    def site(self, va):
        """the new place of the instruction at (or holding) old code address va: (new va or None, evidence)"""
        if va not in self._site:
            self._site[va] = self._find_site(va)
        return self._site[va]

    def _find_site(self, va):
        f = self.o.func(va, True)
        if not f:
            return None, "no function of the old build holds it"
        ins = self.dis(self.o, *f)
        starts = [x.va for x in ins]
        i = bisect.bisect_right(starts, va) - 1
        if i < 0 or va >= ins[i].va + len(ins[i].b):
            return None, "the old code does not decode there"
        d = va - f[0]
        # 1: the whole function
        t = self.alone(f[0])
        if t is not None:
            pat, mask = self.pattern(ins)
            return t + d, f"whole function {f[1] - f[0]} B, {sum(mask)} fixed, 1 match"
        # 2: a window of instructions around it, grown until it is alone in both builds
        last = "no window matches"
        for soft in (False, True):
            for w in (3, 5, 8, 12, 20, 32, 56, 100, 200):
                got, many, none = set(), 0, 0
                for lo, hi in {(max(i - w, 0), min(i + w + 1, len(ins))), (i, min(i + 2 * w + 1, len(ins))),
                               (max(i - 2 * w, 0), i + 1)}:
                    pat, mask = self.pattern(ins[lo:hi], soft)
                    if sum(mask) < 16:
                        many += 1
                        continue
                    t, why = self.alone_at(pat, mask, ins[lo].va, w in (5, 12))
                    many += why == "many"
                    none += why == "none"
                    if t is not None:
                        got.add((t + va - ins[lo].va, len(pat), sum(mask)))
                vas = {g[0] for g in got}
                if len(vas) == 1:
                    g = max(got, key=lambda t: t[2])
                    return g[0], f"{'loose ' if soft else ''}window {g[1]} B, {g[2]} fixed, 1 match" + \
                        (f" ({len(got)} windows agree)" if len(got) > 1 else "")
                if len(vas) > 1:
                    return None, "windows disagree: " + " ".join(f"{v:#x}" for v in sorted(vas))
                last = f"up to {2 * w + 1} instructions: {'more than one match' if many else 'no match'}"
                if (none and not many and w >= 5) or 2 * w > len(ins):
                    break
        # 3: the code around it was rewritten: between two pieces of its function that are alone
        t, why = self.between(f, ins, i)
        if t is not None:
            return t + va - ins[i].va, why
        last += "; " + why
        # 4: many copies of one small function: by its place between two functions that are alone
        t, why = self.by_order(f[0])
        if t is not None:
            return t + d, why
        return None, last + "; " + why

    def anchors(self, f, ins):
        """[(index, new va)]: pieces of 8 instructions of an old function found again in its new one. Which function
        that is, two pieces that are alone in ALL code say; the others only have to be alone inside the two functions"""
        if f[0] in self._anch:
            return self._anch[f[0]]
        n8 = max(len(ins) - 7, 1)
        homes, tried = collections.Counter(), 0
        for k in sorted(range(0, n8, 3), key=lambda k: (k * 7919) % n8):  # spread over the function
            pat, mask = self.pattern(ins[k:k + 8])
            if sum(mask) < 20:
                continue
            t, _ = self.alone_at(pat, mask, ins[k].va, tried < 6)
            tried += 1
            if t is not None:
                homes[self.n.func(t, True)] += 1
                if homes.most_common(1)[0][1] >= 2:
                    break
            if tried >= 60:
                break
        out = []
        g = homes.most_common(1)[0] if homes else (None, 0)
        if g[0] and g[1] >= 2:
            g = g[0]
            ob, nb = self.o.read(f[0], f[1] - f[0]), self.n.read(g[0], g[1] - g[0])
            for k in range(0, n8, 2):
                pat, mask = self.pattern(ins[k:k + 8])
                if sum(mask) < 12:
                    continue
                r = self.regex(pat, mask)
                x, y = [m.start() for m in r.finditer(ob)], [m.start() for m in r.finditer(nb)]
                if len(x) == 1 and len(y) == 1:
                    out.append((k, y[0] + g[0]))
            # in order in both builds: a piece out of order was taken for another
            out = [x for j, x in enumerate(out) if sum((x[1] > y[1]) != (x[0] > y[0]) for y in out if y != x) == 0]
        self._anch[f[0]] = out
        return out

    @staticmethod
    def regex(pat, mask):
        return re.compile(b"".join(re.escape(pat[j:j + 1]) if mask[j] else b"." for j in range(len(pat))), re.S)

    def between(self, f, ins, i):
        """the instruction itself (then with its neighbours), found once between the two nearest pieces found again"""
        an = self.anchors(f, ins)
        if len(an) < 2:
            return None, "no two pieces of its function are found again"
        lo = [x for x in an if x[0] <= i]
        hi = [x for x in an if x[0] > i]
        g = self.n.func(an[0][1], True)
        k0, a0 = lo[-1] if lo else (0, g[0])
        k1, a1 = hi[0] if hi else (len(ins), g[1])
        o0, o1 = ins[k0].va, ins[k1].va if k1 < len(ins) else f[1]
        for w in (0, 1, 2, 3):
            run = ins[max(i - w, 0):i + w + 1]
            pat, mask = self.pattern(run)
            if sum(mask) < 3:
                continue
            r = self.regex(pat, mask)
            a = [m.start() + o0 for m in r.finditer(self.o.read(o0, o1 - o0))]
            b = [m.start() + a0 for m in r.finditer(self.n.read(a0, a1 - a0))]
            if a == [run[0].va] and len(b) == 1:
                return b[0] + ins[i].va - run[0].va, \
                    f"{len(run)} instruction(s), {sum(mask)} fixed, once between two pieces of the function " \
                    f"found again ({len(an)} such pieces; {o1 - o0} B here, {a1 - a0} B there)"
            if not b:
                break
        return None, "rewritten there"

    def alone(self, start):
        """the new start of a function whose whole masked body is alone in both builds"""
        if start not in self._alone:
            f = self.o.func(start)
            t = None
            if f and 32 <= f[1] - f[0] <= 0x4000:
                ins = self.dis(self.o, *f)
                if len(ins) >= 6:
                    pat, mask = self.pattern(ins)
                    if sum(mask) >= 24:
                        t = self.alone_at(pat, mask, start)[0]
            self._alone[start] = t
        return self._alone[start]

    def by_order(self, start, reach=60):
        o, n = self.o._fs, self.n._fs
        i = bisect.bisect_left(o, start)
        ends = []
        for step in (-1, 1):
            for k in range(1, reach):
                j = i + step * k
                if not 0 <= j < len(o):
                    break
                t = self.alone(o[j])
                if t is not None:
                    q = bisect.bisect_left(n, t)
                    if q < len(n) and n[q] == t:
                        ends.append((j, q))
                    break
        if len(ends) != 2:
            return None, "no two neighbours that are alone"
        (a, qa), (b, qb) = ends
        if b - a != qb - qa:
            return None, f"{b - a} functions between its neighbours, {qb - qa} in the new build"
        for k in range(1, b - a):
            f, g = self.o.func(o[a + k]), self.n.func(n[qa + k])
            if f[1] - f[0] != g[1] - g[0]:
                return None, "the functions between its neighbours have other sizes"
        f, g = self.o.func(start), self.n.func(n[qa + i - a])
        pat, mask = self.pattern(self.dis(self.o, *f))
        k = np.frombuffer(mask, np.uint8).astype(bool)
        if (np.frombuffer(pat, np.uint8)[k] != np.frombuffer(self.n.read(g[0], len(pat)), np.uint8)[k]).any():
            return None, "the function at its place differs"
        return g[0], f"function {i - a} of {b - a} between two that are alone, all sizes equal, same masked bytes"

    # ---------------------------------------------------------------- who names an address
    def scan_refs(self, vas, img=None):
        """{va: [address of a 4-byte operand in the code that names it]} (candidates; confirmed by decoding later)"""
        img = img or self.o
        want = np.zeros(img.end + 0x10000, bool)
        for v in vas:
            want[v] = True
        out = collections.defaultdict(list)
        tb = img.tb
        for al in range(4):
            a = np.frombuffer(tb, "<i4", (len(tb) - al) // 4, al)
            pos = np.arange(len(a), dtype=np.int64) * 4 + al + img.t0
            for tail in (4, 5, 6, 8):  # what follows the operand: nothing, imm8, imm16, imm32
                t = pos + tail + a
                ok = (t >= 0) & (t < len(want))
                idx = np.nonzero(ok)[0]
                idx = idx[want[t[idx]]]
                for j in idx.tolist():
                    out[int(t[j])].append((int(pos[j]), tail))
        return out

    def ref_insn(self, img, opnd, target):
        """the instruction whose relative operand sits at `opnd` and names `target`"""
        f = img.func(opnd, True)
        if not f:
            return None
        ins = self.dis(img, *f)
        i = bisect.bisect_right([x.va for x in ins], opnd) - 1
        if i < 0:
            return None
        x = ins[i]
        return x if x.tgt == target and x.toff is not None and x.va + x.toff == opnd else None

    def operand(self, new_va, like):
        """what the relative operand of the new instruction at new_va names; `like` is the old instruction"""
        f = self.n.func(new_va, True)
        if not f:
            return None
        for x in self.dis(self.n, *f):
            if x.va == new_va:
                return x.tgt if x.kind == like.kind and x.toff == like.toff else None
        return None

    def by_refs(self, va, want=8):
        """the new address a data (or function) address moved to, by the code that names it"""
        votes, bad, tried = collections.Counter(), 0, 0
        ops = self.refs.get(va, [])
        for opnd, _ in ops[:: max(1, len(ops) // 40)]:
            x = self.ref_insn(self.o, opnd, va)
            if not x or x.kind == "rel8":
                continue
            tried += 1
            s, _why = self.site(x.va)
            t = self.operand(s, x) if s is not None else None
            if t is None:
                bad += 1
            else:
                votes[t] += 1
            if sum(votes.values()) >= want or tried >= 30:
                break
        if not tried:
            return None, "no code names it"
        if not votes:
            return None, f"{tried} references, none found again"
        t, k = votes.most_common(1)[0]
        rest = sum(votes.values()) - k
        if rest:
            # one odd place (code that was rewritten around it) is allowed when the first bytes agree as well
            w = self.o.read(va, 8)
            if k >= 4 * rest and w and any(w) and w[:4] == (self.n.read(t, 8) or b"")[:4]:
                return t, f"{k} of {tried} references name it, {rest} another ({spread(votes)}); same initial value"
            return None, f"{tried} references disagree: {spread(votes)}"
        return t, f"{k} of {tried} references found again, all name it"

    def by_bytes(self, va, img_kind):
        """unnamed constant data: its own bytes, when they are alone in both files"""
        for n in (16, 32, 64, 128, 256):
            for back in (0, n // 2, n):
                b = self.o.read(va - back, n + back)
                if b is None or len(set(b)) < 8:
                    continue
                if self.o.d.count(b) == 1 and self.n.d.count(b) == 1:
                    o = self.n.d.index(b)
                    for t, f, off, v, p, fs, ms, al in self.n.load:
                        if off <= o < off + fs:
                            return v + o - off + back, f"{n + back} bytes around it occur once in both files"
        return None, "its bytes are not alone"

    def table(self, va, new, slots=12):
        """compare the slots of a pointer table with the matched functions"""
        ok = bad = 0
        for i in range(slots):
            a, b = self.o.rel.get(va + 8 * i), self.n.rel.get(new + 8 * i)
            if a is None and b is None:
                continue
            if a is None or b is None:
                bad += 1
                continue
            if self.o.seg(a) == "text":
                s, _ = self.site(a)
                if s is not None:
                    ok, bad = (ok + 1, bad) if s == b else (ok, bad + 1)
        return ok, bad

    def by_pointer(self, va):
        """by the relocated pointers that hold it, inside pointer tables whose neighbours are matched functions"""
        cand = collections.Counter()
        holders = [k for k, v in self.o.rel.items() if v == va][:4]
        for h in holders:
            for d in range(-8, 9):
                a = self.o.rel.get(h + 8 * d)
                if d and a is not None and self.o.seg(a) == "text":
                    s, _ = self.site(a)
                    for k in self.newptr.get(s, []) if s is not None else []:
                        t = self.n.rel.get(k - 8 * d)
                        if t is not None:
                            cand[t] += 1
        if not cand:
            return None, "no pointer table names it"
        (t, c), rest = cand.most_common(1)[0], sum(cand.values())
        return (t, f"{c} of {rest} table neighbours") if c == rest or c >= 3 * (rest - c) else \
            (None, "pointer tables disagree")

    # ---------------------------------------------------------------- one address
    def one(self, va):
        o, n = self.o, self.n
        if va in o.gotname:
            nm = o.gotname[va]
            g = n.namegot.get(nm, [])
            return (g[0], f"import {nm}") if len(g) == 1 and len(o.namegot[nm]) == 1 else \
                (None, f"import {nm}: {len(g)} slots")
        seg = o.seg(va)
        if seg == "text":
            slot = o.plt_slot(va)
            if not o.func(va):
                a = self.stub(va)
                if a[0] is not None or slot not in o.gotname:
                    return a
            if slot in o.gotname and not o.func(va):
                nm = o.gotname[slot]
                g = n.namegot.get(nm, [])
                st = self.newplt.get(g[0]) if len(g) == 1 else None
                return (st, f"stub of import {nm}") if st else (None, f"import {nm}: no stub")
            s, why = self.site(va)
            f = o.func(va)
            if s is not None and f and f[0] == va and va in self.refs:
                t, w2 = self.by_refs(va, 6)
                if t is not None and t != s:
                    return None, f"the pattern says {s:#x}, its callers say {t:#x}"
                if t is not None:
                    why += f"; {w2}"
            if s is None and f and f[0] == va:
                t, w2 = self.by_refs(va)
                if t is not None:
                    return t, "callers: " + w2
                t, w3 = self.by_pointer(va)
                if t is not None:
                    return t, "pointer tables: " + w3
            return s, why
        if seg is None:
            return None, "outside the image"
        t, why = self.by_refs(va)
        if t is None and "disagree" not in why and seg in ("rodata", "data", "relro"):
            t2, w2 = self.by_bytes(va, seg)
            if t2 is not None:
                t, why = t2, w2 + f" ({why})"
        if t is not None and n.seg(t) != seg:
            return None, f"{t:#x} lies in {n.seg(t)}, the old one in {seg}"
        if t is not None and seg == "relro" and va in o.rel:
            ok, bad = self.table(va, t)
            why += f"; table slots {ok} same, {bad} not"
            if bad > ok:
                return None, why
        return t, why

    def stub(self, va):
        """an import stub: by its own import's name, or (this copy's stub was patched) by the stubs on both sides"""
        def by_name(x):
            nm = self.o.gotname.get(self.o.plt_slot(x))
            g = self.n.namegot.get(nm, [])
            return (self.newplt.get(g[0]), nm) if nm and len(g) == 1 else (None, nm)
        t, nm = by_name(va)
        if t is not None:
            return t, f"stub of import {nm}"
        if va & 15:
            return None, "no function of the old build holds it"
        sides = []
        for step in (-16, 16):
            for k in range(1, 6):
                t, nm = by_name(va + step * k)
                if t is not None:
                    sides.append(t - step * k)
                    break
        if len(sides) == 2 and sides[0] == sides[1]:
            return sides[0], "import stub without a name in this copy, by the stubs on both sides"
        return None, "no function of the old build holds it"

    def prepare(self, vas):
        self.refs = self.scan_refs(vas)
        self.newptr = collections.defaultdict(list)
        for k, v in self.n.rel.items():
            self.newptr[v].append(k)
        self.newplt = {}
        lo = max(int(self.n.fend.max()) - 0x100000, self.n.t0)
        b = self.n.read(lo, self.n.t1 - lo)
        p = b.find(b"\xff\x25")
        while p >= 0:
            s = self.n.plt_slot(lo + p) if lo + p + 6 <= self.n.t1 else None
            if s in self.n.gotname:
                self.newplt.setdefault(s, lo + p)
            p = b.find(b"\xff\x25", p + 1)


def load_list(path):
    out = []
    for ln, l in enumerate(open(path, encoding="utf-8"), 1):
        l = l.split("#")[0].split()
        if not l:
            continue
        if len(l) < 2:
            raise SystemExit(f"{path}:{ln}: want 'name hex-va'")
        out.append((l[0], int(l[1], 16)))
    return out


W = None


def start(old, new, same, vas):
    global W
    o = Elf(old)
    W = Matcher(o, o if same else Elf(new))
    W.prepare(vas)


def work(part):
    return [(k, name, va, W.o.seg(va)) + tuple(W.one(va)) for k, name, va in part]


def match(old, new, lst, same=False, jobs=1):
    """[(name, old va, segment, new va or None, why)] in the list's order"""
    vas = {x[1] for x in lst}
    parts = collections.defaultdict(list)  # the addresses of one 64 KiB of code together: they share functions
    for k, x in enumerate(lst):
        parts[x[1] >> 16].append((k, x[0], x[1]))
    parts = sorted(parts.values(), key=len, reverse=True)
    out = [None] * len(lst)
    if jobs <= 1:
        start(old, new, same, vas)
        got = map(work, parts)
    else:
        pool = multiprocessing.get_context("spawn").Pool(min(jobs, len(parts)), start, (old, new, same, vas))
        got = pool.imap_unordered(work, parts)
    for g in got:
        for r in g:
            out[r[0]] = r[1:]
    if jobs > 1:
        pool.close()
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("old")
    ap.add_argument("new")
    ap.add_argument("--addrs", required=True)
    ap.add_argument("--out")
    ap.add_argument("--only")
    ap.add_argument("--self-test", action="store_true", help="old and new are one file: every address must map to itself")
    ap.add_argument("--jobs", type=int, default=1, help="processes (about 1 GiB each)")
    a = ap.parse_args()
    lst = load_list(a.addrs)
    if a.only:
        lst = [x for x in lst if re.search(a.only, x[0])]
    res, miss, wrong = {}, 0, 0
    for name, va, seg, t, why in match(a.old, a.new, lst, a.self_test, a.jobs):
        res["%#x" % va] = {"name": name, "old": va, "new": t, "seg": seg, "why": why}
        miss += t is None
        odd = a.self_test and t is not None and t != va
        wrong += odd
        print(f"{name:34s} {va:#010x} {str(seg):7s} " + (f"-> {t:#010x}  {why}" if t is not None else f"NOT FOUND: {why}")
              + ("  WRONG" if odd else ""))
    print(f"{len(lst)} addresses: {len(lst) - miss} found, {miss} not found" + (f", {wrong} WRONG" if a.self_test else ""))
    if a.out:
        json.dump(res, open(a.out, "w", newline="\n"), indent=1)
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
