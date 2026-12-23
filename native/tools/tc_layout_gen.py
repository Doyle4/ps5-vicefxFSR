#!/usr/bin/env python3
"""The timecycle data's shape on 01.003.001 (native/one/tc_layout.h) -> native/one/game_tc_0103.h, PRIVATE.

usage: python3 -I tc_layout_gen.py <01.002.001 eboot.elf> <01.003.001 eboot.elf> <game_tc_0103.h>

Both eboots decrypted. Everything is read, nothing assumed: the two variable tables are compared by name hash (every old
variable must be there, in the same order), the sample's size is the one the blend multiplies by, and the second frame
array is where the code that uses both arrays says. Any disagreement stops it.
"""
import collections
import re
import struct
import sys

ROW = 24
OLD = dict(vars=0x9e48870, upd=0xd799580, ren=0xd79ac40, store=0xd7971c8, sample=0xb00, region=0x8f00, cycle=0x11e40)
SAMPLES, REGIONS, HEAD = 13, 2, 0x20


def fail(msg):
    sys.exit("tc_layout_gen.py: " + msg)


class Elf:
    def __init__(self, path):
        self.b = open(path, "rb").read()
        if self.b[:4] != b"\x7fELF":
            fail(path + ": not a decrypted ELF")
        off, n = struct.unpack_from("<Q", self.b, 0x20)[0], struct.unpack_from("<H", self.b, 0x38)[0]
        segs = [struct.unpack_from("<IIQQQQQQ", self.b, off + 56 * i) for i in range(n)]
        self.segs = [(s[3], s[5], s[2]) for s in segs if s[0] == 1]
        va, size, at = self.segs[0]
        self.text = self.b[at:at + size]

    def at(self, va, n):
        for v, size, off in self.segs:
            if v <= va and va + n <= v + size:
                return self.b[off + va - v:off + va - v + n]
        fail("nothing at %#x" % va)

    def table(self, va):
        """the variables' hashes, in order: rows whose first word counts up from 0"""
        out = []
        while True:
            i, h = struct.unpack("<II", self.at(va + ROW * len(out), 8))
            if i != len(out):
                return out
            out.append(h)

    def refs(self, va):
        """lea r64, [rip + d] / mov r64, [rip + d] that name va"""
        out = []
        for m in re.finditer(rb"[\x48\x4c][\x8b\x8d][\x05\x0d\x15\x1d\x25\x2d\x35\x3d]", self.text):
            p = m.start()
            if p + 7 <= len(self.text) and p + 7 + struct.unpack_from("<i", self.text, p + 3)[0] == va:
                out.append(p)
        return out

    def muls(self, lo, hi):
        """imul r64, r/m64, imm32 between lo and hi: the constants"""
        out = collections.Counter()
        t = self.text
        for p in range(lo, hi):
            if t[p] in (0x48, 0x49, 0x4c, 0x4d) and t[p + 1] == 0x69:
                modrm, q = t[p + 2], p + 3
                mod, rm = modrm >> 6, modrm & 7
                q += (1 if rm == 4 and mod != 3 else 0) + {0: 0, 1: 1, 2: 4, 3: 0}[mod]
                out[struct.unpack_from("<I", t, q)[0]] += 1
        return out


def find_table(elf, first):
    """the variable table: the row {0, hash 0} followed by {1, hash 1}, once"""
    hits = []
    for va, size, off in elf.segs[1:]:
        p = elf.b.find(struct.pack("<II", 0, first[0]), off, off + size)
        while p >= 0:
            if elf.b[p + ROW:p + ROW + 8] == struct.pack("<II", 1, first[1]):
                hits.append(va + p - off)
            p = elf.b.find(struct.pack("<II", 0, first[0]), p + 1, off + size)
    if len(hits) != 1:
        fail("the variable table: %d places" % len(hits))
    return hits[0]


def blend_sizes(elf, store):
    """near a read of the store: the three sizes the blend multiplies by, {sample, region, cycle}"""
    for p in elf.refs(store):
        c = elf.muls(p, min(p + 0x180, len(elf.text) - 16))
        for s in c:
            if s % 16 == 0 and s * SAMPLES in c and 2 * HEAD + REGIONS * SAMPLES * s in c:
                return s, s * SAMPLES, 2 * HEAD + REGIONS * SAMPLES * s
    fail("no blend found beside the store %#x" % store)


def main():
    if len(sys.argv) != 4:
        fail("usage: tc_layout_gen.py <old.elf> <new.elf> <out.h>")
    old, new = Elf(sys.argv[1]), Elf(sys.argv[2])
    here = __import__("os").path.dirname(__import__("os").path.abspath(sys.argv[3]))
    pairs = dict((int(a, 16), int(b, 16)) for a, b in
                 re.findall(r"\{0x([0-9a-f]+)u, 0x([0-9a-f]+)u\}", open(here + "/game_build_0103.h").read()))
    a, b = old.table(OLD["vars"]), new.table(pairs[OLD["vars"]])
    if find_table(new, a) != pairs[OLD["vars"]]:
        fail("the variable table is not where game_build_0103.h says")
    if len(a) != 1407 or len(set(b)) != len(b):
        fail("the tables: %d and %d variables" % (len(a), len(b)))
    have = set(a)
    added = [i for i, h in enumerate(b) if h not in have]
    if [h for h in b if h in have] != a:
        fail("an old variable is gone or moved: the numbers cannot be told by the added ones alone")
    if blend_sizes(old, OLD["store"]) != (OLD["sample"], OLD["region"], OLD["cycle"]):
        fail("the old eboot's sizes are not read back")
    sample, region, cycle = blend_sizes(new, pairs[OLD["store"]])
    if 2 * len(b) > sample:
        fail("%d variables do not fit a sample of %#x" % (len(b), sample))
    # the second array: named right beside the first one, by the same code
    def ren(elf, upd, want=None):
        c = collections.Counter()
        for p in elf.refs(upd):
            for q in range(max(0, p - 24), p + 24):
                t = elf.text
                if t[q] in (0x48, 0x4c) and t[q + 1] in (0x8b, 0x8d) and t[q + 2] & 0xc7 == 5:
                    d = q + 7 + struct.unpack_from("<i", t, q + 3)[0] - upd
                    if 0x1000 <= d <= 0x4000:
                        c[d] += 1
        return c.most_common(3)
    ro, rn = ren(old, OLD["upd"]), ren(new, pairs[OLD["upd"]])
    if not ro or ro[0][0] != OLD["ren"] - OLD["upd"] or not rn or rn[0][1] < 3 or (len(rn) > 1 and rn[1][1] * 2 > rn[0][1]):
        fail("the second array: old %s, new %s" % (ro, rn))
    out = ["/* generated by native/tools/tc_layout_gen.py - do not edit. PRIVATE, as game_build_0103.h: read from the game's",
           " * own code (01.003.001). Never in a public cut, a release's source, a post or an issue without the owner's word */",
           "#pragma once",
           "#define GB_0103_TC_VARS %du /* 01.002.001: %d */" % (len(b), len(a)),
           "#define GB_0103_TC_SAMPLE %#xu /* the blend's: a region %#x, a cycle %#x */" % (sample, region, cycle),
           "#define GB_0103_TC_REN_OFF %#xu /* named beside the first array at %d places */" % rn[0],
           "/* the variables only this build has, by their own numbers, lowest first */",
           "static const uint16_t GB_0103_TC_ADDED[%d] = {%s};" % (len(added), ", ".join(map(str, added)))]
    open(sys.argv[3], "w", newline="\n").write("\n".join(out) + "\n")
    print("\n".join(out[3:]))


main()
