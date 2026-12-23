"""Write the tables of another game build from build_match.py's answers (PC only, reads both eboots, writes headers):

  native/one/game_build_0103.h     PRIVATE: the pairs {address on 01.002.001, address here}, the original bytes that hold
                                   an operand of their own here, and this build's fingerprint
  native/one/game_patches_0103.h   PRIVATE: the built-in game patches for this build, the same list as game_patches.h

A patch goes in only when every line of it is proven: its site was found again, the new eboot has the old original bytes
there (rip and call operands aside), and every address its instructions name was found too - those operands are written
again for the new place. Anything else leaves the patch without lines, with the reason beside it (patches.inc logs it).
What a person proved by hand comes from the --hand file, and is checked against the new eboot like the rest.

usage: python -I build_gen.py OLD.elf NEW.elf --map MAP.json --hand HAND.txt --ver 01.003.001 --out native/one
HAND.txt:  map OLD NEW why...                  an address the tool does not decide
           pad OLD-LO OLD-HI NEW-LO            a range of our own that moves as one piece (padding, page tails)
           line PATCH K NEW ORIG-HEX NEW-HEX   line K of a patch, rewritten here
           field PATCH K REG OLD NEW why...    the code of line K reads [REG + OLD], here [REG + NEW]
           checked PATCH why...                every other field and number its own code uses is what it was

A new build can also move the fields of the game's structures, a function's own variables and the distance between two
places (01.003.001 did all three): a patch's own code then reads the wrong place with every address right. So a patch
whose bytes name a field its original code does not is left out until a person has compared the game's functions that
use it and said so in the hand file ("field" for one that moved, "checked" for the patch).
"""
import argparse, collections, json, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_match as bm  # noqa: E402 - next to this script (-I leaves its folder out)
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_REG_INVALID, X86_REG_RIP, X86_REG_RSP  # noqa: E402

GP_BASE = 0x400000

Op = collections.namedtuple("Op", "line insn field target end size")  # field: its 4 bytes; size: what is read there

FP = [(0x8F678E0, 0x10, "RegisterBuffers2 PLT stub (m2inj's hook)"), (0x8F69210, 0x10, "SetFlip PLT stub (m3b3c's hook)"),
      (0x8F67550, 0x10, "the PSSR availability check the backport patched"),
      (0x2AFBFC0, 0x100, "the fallback upscaler's constructor"), (0x62E8200, 0xE00, "the upscaler's shader-slot setup"),
      (0x62EAE60, 0x800, "the upscaler's apply (mvview's hook, the world wait)")]
PSSR_STUB = 0x8F67550  # both dumps come from packages with this check patched: its original is made from its neighbours


def decode(m, b, va):
    """(address, size, field offset, target, bytes read) of each instruction; field None = no operand relative to it"""
    for i in m.cs.disasm(b, va):
        f = t = None
        n = 0
        for op in i.operands:
            if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP:
                f, t = i.disp_offset, i.address + i.size + op.mem.disp
                n = 0 if i.mnemonic == "lea" else op.size
            elif op.type == X86_OP_IMM and (i.group(1) or i.group(2)) and i.imm_size == 4:
                f, t = i.imm_offset, op.imm
        yield i.address, i.size, f, t, n


def insn_start(e, m, va):
    """where the instruction that holds this code byte starts (the padding after the code has none: the byte itself)"""
    if va >= e.t1:
        return va
    f = e.func(va, True)
    if not f:
        return None
    for x in m.dis(e, *f):
        if x.va <= va < x.va + len(x.b):
            return x.va
    return None


def operands(e, m, lines):
    """the rip and rel32 operands that touch the lines [(va, bytes)] once all of them are written over e's code"""
    out = []
    for k, (va, b) in enumerate(lines):
        if e.seg(va) != "text" and not e.t1 <= va < (e.t1 + 0x3FFF & ~0x3FFF):
            continue  # a value, not code
        s = insn_start(e, m, va)
        if s is None:
            continue
        lo, hi = s, va + len(b) + 16
        buf = bytearray(e.read(lo, hi - lo) if hi <= e.t1 else b"".join(e.read(x, 1) if x < e.t1 else b"\0" for x in range(lo, hi)))
        for v2, b2 in lines:
            for j, c in enumerate(b2):
                if lo <= v2 + j < hi:
                    buf[v2 + j - lo] = c
        for at, size, f, t, rs in decode(m, bytes(buf), lo):
            if at >= va + len(b):
                break
            if f is not None and at + f < va + len(b) and at + f + 4 > va:
                out.append(Op(k, at, at + f, t, at + size, rs))
    return out


def fnv(b, h=0xCBF29CE484222325):
    for c in b:
        h = (h ^ c) * 0x100000001B3 & 0xFFFFFFFFFFFFFFFF
    return h


class Map:
    def __init__(self, old, new, answers, hand):
        self.pairs, self.why, self.pads, self.lines, self.byhand = {}, {}, [], {}, set()
        self.fields, self.checked = {}, set()
        for name, r in answers.items():
            if r["new"] is not None:
                self.pairs[r["old"]] = r["new"]
                self.why[r["old"]] = r["why"]
        for l in open(hand, encoding="utf-8"):
            f = l.split("#")[0].split()
            if not f:
                continue
            if f[0] == "map":
                self.pairs[int(f[1], 16)] = int(f[2], 16)
                self.why[int(f[1], 16)] = "by hand: " + " ".join(f[3:])
                self.byhand.add(int(f[1], 16))
            elif f[0] == "pad":
                self.pads.append(tuple(int(x, 16) for x in f[1:4]))
            elif f[0] == "line":
                self.lines[f[1], int(f[2])] = (int(f[3], 16), bytes.fromhex(f[4]), bytes.fromhex(f[5]))
            elif f[0] == "field":
                self.fields.setdefault((f[1], int(f[2])), []).append((f[3], int(f[4], 0), int(f[5], 0)))
            elif f[0] == "checked":
                self.checked.add(f[1])
            else:
                raise SystemExit("hand file: " + l)

    def __call__(self, va):
        if va in self.pairs:
            return self.pairs[va]
        for lo, hi, now in self.pads:
            if lo <= va < hi:
                return now + va - lo
        return None


def same_code(o, n, m, mp, va, now, size):
    """the operands of [va, va + size) that differ in the new build: {field va: 4 new bytes}; a string = not the same"""
    a, b = o.read(va, size), n.read(now, size)
    s = insn_start(o, m, va)
    fields = [(at + f, t, at + sz) for at, sz, f, t, _ in decode(m, o.read(s, va + size + 16 - s), s) if f is not None]
    diff = {i for i in range(size) if a[i] != b[i]}
    out = {}
    for fva, t, end in fields:
        cover = {i for i in range(size) if fva <= va + i < fva + 4}
        if not cover or fva >= va + size:
            continue
        diff -= cover
        nb = n.read(now + fva - va, 4)
        if nb == o.read(fva, 4):
            continue
        want = mp(t)
        got = now + end - va + struct.unpack("<i", nb)[0]
        if want is not None and want != got:
            return "the operand at %#x names %#x, not %#x" % (fva, got, want)
        out[fva] = nb
    if diff:
        return "other bytes at +%s" % ",".join("%#x" % i for i in sorted(diff)[:4])
    return out


def swap_fields(m, va, b, moves):
    """the line's code with [reg + old] made [reg + new], in place"""
    out, left = bytearray(b), set(moves)
    for i in m.cs.disasm(b, va):
        for op in i.operands:
            if op.type != X86_OP_MEM or op.mem.base in (X86_REG_RIP, X86_REG_INVALID):
                continue
            for r, was, now in moves:
                if i.reg_name(op.mem.base) == r and op.mem.disp == was:
                    lim = 1 << 8 * i.disp_size - 1
                    assert -lim <= now < lim, "%s: %#x does not fit" % (i.mnemonic, now)
                    at = i.address - va + i.disp_offset
                    out[at:at + i.disp_size] = (now & (1 << 8 * i.disp_size) - 1).to_bytes(i.disp_size, "little")
                    left.discard((r, was, now))
    assert not left, "no code reads %s" % left
    return bytes(out)


def names(m, va, b):
    """{(register, offset)} of the memory operands of the code b"""
    return {(i.reg_name(op.mem.base), op.mem.disp) for i in m.cs.disasm(b, va) if i.mnemonic != "nop" for op in i.operands
            if op.type == X86_OP_MEM and op.mem.base not in (X86_REG_RIP, X86_REG_RSP, X86_REG_INVALID)}


def own_code(o, m, lines, pads):
    """what the entry's bytes name on their own: fields its original code there does not, absolute addresses in the image"""
    fields, before, absolute = set(), set(), []
    for va, ob, b in lines:
        pad = any(lo <= va < hi for lo, hi, _ in pads)
        if o.seg(va) != "text" and not pad:
            continue  # a value, not code
        s = insn_start(o, m, va)
        if s is None:
            continue
        head = o.read(s, va - s) if s < va else b""
        fields |= names(m, s, head + b)
        if not pad:  # an instruction of the game's moved into the padding: its bytes are compared at its site
            before |= names(m, s, head + ob)
        for i in m.cs.disasm(b, va):
            for op in i.operands:
                if op.type == X86_OP_MEM and op.mem.base != X86_REG_RIP:
                    if op.mem.base == X86_REG_INVALID and GP_BASE <= op.mem.disp < GP_BASE + 0xF000000:
                        absolute.append((i.address, op.mem.disp))
                elif op.type == X86_OP_IMM and not (i.group(1) or i.group(2)) and i.imm_size >= 4 and \
                        GP_BASE + 0x1000 <= op.imm < GP_BASE + 0xE800000 and op.imm & 0xFFFFF:
                    if pad:
                        absolute.append((i.address, op.imm))
    return sorted("%s%+#x" % f for f in fields - before), absolute


def convert(o, n, m, mp, pid, lines):
    """the patch's lines on the new build [(va, original, patched)], or a string: why not"""
    fields, absolute = own_code(o, m, lines, mp.pads)
    if absolute and pid not in mp.checked:
        return "its code holds a fixed address, %#x" % absolute[0][1]
    if fields and pid not in mp.checked:
        return "fields nobody compared: " + " ".join(fields)
    lines = [(va, ob, swap_fields(m, va, pb, mp.fields[pid, k]) if (pid, k) in mp.fields else pb)
             for k, (va, ob, pb) in enumerate(lines)]
    res = []
    news = operands(o, m, [(va, pb) for va, _, pb in lines])
    for k, (va, ob, pb) in enumerate(lines):
        if (pid, k) in mp.lines:
            now, wo, wp = mp.lines[pid, k]
            got = n.read(now, len(wo))
            if got != wo and (got is not None or any(wo)):  # None: the padding, zeros the file does not hold
                return "line %d (by hand): the eboot has other bytes at %#x" % (k, now)
            res.append((now, wo, wp))
            continue
        now = mp(va)
        s = insn_start(o, m, va) if o.seg(va) == "text" else None
        if s is not None and s != va:  # the line starts inside an instruction: that one must have moved with it
            t = mp(s)
            if t is None and now is not None and o.read(s, va - s) == n.read(now - va + s, va - s):
                t = now - va + s
            if t is None or now is not None and t + va - s != now:
                return "line %d: its instruction %#x is not found" % (k, s)
            now = t + va - s
        if now is None:
            return "line %d (%#x) is not found" % (k, va)
        if va == PSSR_STUB:
            nb = pssr_stub(n, mp)[:len(ob)]
        elif s is not None:
            r = same_code(o, n, m, mp, va, now, len(ob))
            if isinstance(r, str):
                return "line %d (%#x -> %#x): %s" % (k, va, now, r)
            nb = n.read(now, len(ob))
        else:
            nb = ob  # the padding, a value in the padding of the read-only data: zero in both
            got = n.read(now, len(ob)) if n.off(now, len(ob)) is not None else None
            if got is not None and got != ob:
                return "line %d (%#x -> %#x): other bytes" % (k, va, now)
        p = bytearray(pb)
        for op in news:
            if op.line != k:
                continue
            t, end = mp(op.target), now + op.end - va
            if t is None:
                return "line %d: the address it names, %#x, is not found" % (k, op.target)
            ours = any(lo <= op.target < hi for lo, hi, _ in mp.pads)  # our own words: what the file holds there is not loaded
            if op.size and not ours and o.off(op.target, op.size) is not None and o.read(op.target, op.size) != n.read(t, op.size):
                return "line %d: the value it reads at %#x is another at %#x" % (k, op.target, t)
            nd = struct.pack("<i", t - end)
            for j in range(4):
                if 0 <= op.field + j - va < len(p):
                    p[op.field + j - va] = nd[j]
        res.append((now, nb, bytes(p)))
    return res


def pssr_stub(n, mp):
    """the check's import stub as linked: jmp [slot]; push index; jmp plt0 - from the stub before it"""
    at = mp(PSSR_STUB)
    p = n.read(at - 0x10, 0x10)
    assert p[:2] == b"\xff\x25" and p[6] == 0x68 and p[11] == 0xE9, "the stub before the PSSR check's"
    slot = at - 0x10 + 6 + struct.unpack_from("<i", p, 2)[0] + 8
    plt0 = at - 0x10 + 16 + struct.unpack_from("<i", p, 12)[0]
    q = b"\xff\x25" + struct.pack("<i", slot - at - 6) + b"\x68" + struct.pack("<I", struct.unpack_from("<I", p, 7)[0] + 1)
    q += b"\xe9" + struct.pack("<i", plt0 - at - 16)
    assert n.read(at + 3, 13) == q[3:], "the PSSR check's stub: only its first 3 bytes are patched in the dump"
    return q


def marks(o, n):
    """four places of the new build's read-only data that name it (wl_subject.h's build test): 16 bytes found once, and
    not what 01.002.001 has there"""
    out = []
    ro = [p for p in n.ph if p[0] == 1 and not p[1] & 3]  # PT_LOAD, neither run nor written
    blob = {p[3]: n.read(p[3], p[5]) for p in ro}
    for near in (0x90ABC60, 0x93C2780, 0x9806BC0, 0x9C4B6F0):
        lo = next((v for v in blob if v <= near < v + len(blob[v])), None)
        for va in range(near, near + 0x4000, 16) if lo is not None else ():
            b = blob[lo][va - lo:va - lo + 16]
            if len(b) == 16 and len(set(b)) >= 12 and b != o.read(va, 16) and sum(d.count(b) for d in blob.values()) == 1:
                out.append((va, b))
                break
    assert len(out) == 4, "the build's marks"
    return out


def carr(b):
    return ", ".join("0x%02x" % x for x in b)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("old"), ap.add_argument("new")
    for x in ("--map", "--hand", "--ver", "--out"):
        ap.add_argument(x, required=True)
    a = ap.parse_args()
    import build_addrs
    o, n = bm.Elf(a.old), bm.Elf(a.new)
    m = bm.Matcher(o, n)
    mp = Map(o, n, json.load(open(a.map)), a.hand)
    tag = "".join(a.ver.split(".")[:2])[1:]  # 01.003.001 -> 1003
    tag = "0" + tag[0] + tag[-2:] if len(tag) == 4 else tag
    head = "/* generated by native/tools/build_gen.py - do not edit. PRIVATE: the game's own offsets (%s). Never in a public\n" \
           " * cut, a release's source, a post or an issue without the owner's word */\n#pragma once\n" % a.ver
    # the patches
    pats, note = [], []
    wrong = [(va, now) for va, now in mp.pairs.items() for lo, hi, to in mp.pads if lo <= va < hi and now != to + va - lo]
    assert not wrong, "looked up inside a range of our own: %#x -> %#x" % wrong[0]
    for pid, name, lines in build_addrs.game_patches():
        r = convert(o, n, m, mp, pid, lines)
        pats.append((pid, name, [] if isinstance(r, str) else r))
        note.append(r if isinstance(r, str) else "")
        print("%-16s %s" % (pid, r if isinstance(r, str) else "%d lines" % len(r)))
    with open(os.path.join(a.out, "game_patches_%s.h" % tag), "w", newline="\n") as f:
        f.write(head)
        seen = {}
        for i, (pid, name, lines) in enumerate(pats):
            for k, (va, ob, pb) in enumerate(lines):
                for w, b in (("o", ob), ("n", pb)):
                    if b not in seen:
                        seen[b] = "gq_%s%d_%d" % (w, i, k)
                        f.write("static const uint8_t %s[] = {%s};\n" % (seen[b], carr(b)))
            if lines:
                f.write("static const struct gp_line gq_l%d[] = { /* %s */\n" % (i, name))
                for va, ob, pb in lines:
                    f.write("    {%#010x, %d, %s, %s},\n" % (va + 0x400000, len(ob), seen[ob], seen[pb]))
                f.write("};\n")
        f.write("static const struct gp_patch GP_PATCHES_%s[] = {\n" % tag)
        for i, (pid, name, lines) in enumerate(pats):
            f.write('    {"%s", "%s", %d, %s},%s\n' % (pid, name, len(lines), "gq_l%d" % i if lines else "0",
                                                     " /* not on this build: %s */" % note[i] if note[i] else ""))
        f.write("};\n")
    # the pairs: what the constants say, the operands of the patches are not needed at run time
    need = {va: nm for va, nm in build_addrs.constants().items()}
    for va in mp.byhand:  # ends of ranges and the like: the sources name them in ways build_addrs leaves out
        need.setdefault(va, "")
    miss = []
    with open(os.path.join(a.out, "game_build_%s.h" % tag), "w", newline="\n") as f:
        f.write(head)
        f.write("#define GB_%s_PARAM %#xu /* the program parameters (\"ORBI\" at +8): how the module tells the build */\n" % (
            tag, next(p for p in n.ph if p[0] == 0x61000001)[3]))
        f.write("static const struct gb_mark GB_%s_MARKS[4] = { /* read-only data only this build has */\n" % tag)
        for va, b in marks(o, n):
            f.write("    {%#xu, {%s}},\n" % (va, carr(b)))
        f.write("};\n")
        f.write("static const struct gb_pair GB_%s_MAP[] = { /* by the address on 01.002.001 */\n" % tag)
        for va in sorted(need):
            now = mp(va)
            if now is None:
                miss.append((va, need[va]))
            elif va in mp.pairs and not any(lo <= va < hi for lo, hi, _ in mp.pads):
                f.write("    {%#xu, %#xu}, /* %s: %s */\n" % (va, now, need[va], mp.why[va].replace("*/", "")))
        f.write("};\n")
        for va, nm in miss:
            f.write("/* not found: %#x %s */\n" % (va, nm))
        f.write("static const struct gb_range GB_%s_RANGES[] = { /* our own places: each moves as one piece */\n" % tag)
        for lo, hi, now in mp.pads:
            f.write("    {%#xu, %#xu, %#xu},\n" % (lo, hi, now))
        f.write("};\n")
        f.write("static const struct gb_region GB_%s_FP[] = { /* the fingerprint */\n" % tag)
        for va, size, why in FP:
            b = pssr_stub(n, mp)[:3] + n.read(mp(va) + 3, 13) if va == PSSR_STUB else n.read(mp(va), size)
            f.write("    {%#xu, %#xu, %#xu, 0x%016xull}, /* %s */\n" % (va, mp(va), size, fnv(b), why))
        f.write("};\n")
        # original bytes the sources check that hold another operand here
        f.write("static const struct gb_fix GB_%s_FIX[] = { /* 4 bytes of an original, by their address on 01.002.001 */\n" % tag)
        fix, bad = {}, []
        for nm, va, size in build_addrs.sites():
            now = mp(va)
            r = "not found" if now is None else same_code(o, n, m, mp, va, now, size)
            if isinstance(r, str):
                bad.append((nm, va, r))
            else:
                fix.update(r)
        q = pssr_stub(n, mp)  # a backport or a patch may have changed the stub in the dump: as linked, not as read
        fix.update({PSSR_STUB + k: q[k:k + 4] for k in (2, 7, 12)})
        for va in sorted(fix):
            f.write("    {%#xu, {%s}},\n" % (va, carr(fix[va])))
        f.write("};\n")
        f.write("static const uint32_t GB_%s_BAD[] = { /* sites whose code is another here: never written */\n" % tag)
        for nm, va, r in bad:
            f.write("    %#xu, /* %s: %s */\n" % (va, nm, r))
        f.write("    0};\n")
    print("%d addresses in the sources, %d without a place here: %s" % (
        len(need), len(miss), ", ".join("%s %#x" % (x[1], x[0]) for x in miss)))
    print("%d originals with their own operand, sites that differ: %s" % (len(fix), bad))


if __name__ == "__main__":
    sys.exit(main())
