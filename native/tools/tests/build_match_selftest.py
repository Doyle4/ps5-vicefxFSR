"""build_match.py and build_gen.py on two small made-up eboots (no game bytes): the second has its functions in another
order, one new function and one new word of data, one function rewritten, and two that are the same.
  python -I native/tools/tests/build_match_selftest.py        (needs capstone and numpy, like the tools)"""
import os, random, struct, sys, tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import build_gen as bg  # noqa: E402
import build_match as bm  # noqa: E402

DATA = 0x20000


def function(seed, data, callee, rewritten=False):
    """[(bytes, None | ("mem", name) | ("call", name))]: a prologue, a few loads, stores and calls, a return"""
    r = random.Random(seed)
    out = [(b"\x55", None), (b"\x48\x89\xe5", None)]
    for k in range(12):
        out.append((b"\x05" + struct.pack("<I", r.getrandbits(31) ^ (0x5A5A if rewritten else 0)), None))  # add eax, imm32
        out.append((b"\x8b\x05", ("mem", data[k % len(data)])))   # mov eax, [rip + ..]
        if k % 4 == 1:
            out.append((b"\xe8", ("call", callee)))
        if k % 4 == 2:
            out.append((b"\x89\x83" + struct.pack("<I", 0x100 + 8 * r.randrange(64)), None))  # mov [rbx + ..], eax
    return out + [(b"\x5d", None), (b"\xc3", None)]


def elf(path, order, data, rewritten=(), same=()):
    """writes the file; returns {name: va} of the functions, the words, and the start of each instruction (name, k)"""
    body = {n: function("one" if n in same else n, ["w1", "w2", "w3"], "leaf", n in rewritten) for n in order if n != "leaf"}
    body["leaf"] = [(b"\x31\xc0", None), (b"\x05" + b"\x11\x22\x33\x44", None), (b"\xc3", None)]
    va, at = {}, 0x1000
    for n in order:
        va[n] = at
        for k, (b, ref) in enumerate(body[n]):
            va[n, k] = at
            at += len(b) + (4 if ref else 0)
        va[n, "end"] = at
        at = (at + 31) & ~15
    for k, n in enumerate(data):
        va[n] = DATA + 0x100 + 4 * k
    text = bytearray(b"\xcc" * (at - 0x1000))
    for n in order:
        for k, (b, ref) in enumerate(body[n]):
            p = va[n, k]
            q = b + (struct.pack("<i", va[ref[1]] - (p + len(b) + 4)) if ref else b"")
            text[p - 0x1000:p - 0x1000 + len(q)] = q
    # .eh_frame_hdr with its sorted table, and a 16-byte record a function (only its size at +12 is read)
    hva = 0x10000
    fde = hva + 12 + 8 * len(order)
    hdr = struct.pack("<BBBBiI", 1, 0x1B, 3, 0x3B, 0, len(order))
    for k, n in enumerate(order):
        hdr += struct.pack("<ii", va[n] - hva, fde + 16 * k - hva)
    for n in order:
        hdr += struct.pack("<IIII", 12, 0, 0, va[n, "end"] - va[n])
    words = b"\0" * 0x100 + b"".join(struct.pack("<I", 0x1000 + sum(map(ord, n))) for n in data)
    segs = [(1, 1, 0x1000, bytes(text)), (1, 4, hva, hdr), (1, 6, DATA, words), (0x6474E550, 4, hva, hdr)]
    out = bytearray(b"\x7fELF" + b"\0" * 60)
    struct.pack_into("<Q", out, 0x20, 64), struct.pack_into("<H", out, 0x38, len(segs))
    off, ph, blob = 0x200, b"", b""
    for t, f, v, b in segs:
        ph += struct.pack("<IIQQQQQQ", t, f, off + len(blob), v, v, len(b), len(b), 16)
        blob += b + b"\0" * (-len(b) % 16)
    out = (bytes(out) + ph).ljust(0x200, b"\0") + blob
    open(path, "wb").write(out)
    return va


def check(ok, what):
    if not ok:
        raise SystemExit("FAILED: " + what)


def main():
    names = ["f%02d" % k for k in range(20)]
    with tempfile.TemporaryDirectory() as d:
        a, b = os.path.join(d, "a.elf"), os.path.join(d, "b.elf")
        same = ("f18", "f19")
        va = elf(a, ["leaf"] + names, ["w1", "w2", "w3", "w4"], same=same)
        mix = names[7:] + ["new"] + names[:7]
        vb = elf(b, mix[:9] + ["leaf"] + mix[9:], ["w0", "w1", "w2", "w3", "w4"], rewritten=("f05",), same=same)
        lst = [("%s+%s" % (n, k), va[n, k]) for n in names for k in (0, 5, 9)] + [(w, va[w]) for w in ("w1", "w2", "w3", "w4")]
        # the file against itself: every address gives itself; the two that are the same are told by their neighbours, or not
        for name, v, _, t, why in bm.match(a, a, lst, same=True):
            check(t in (v, None) and (t == v or name[:3] in same or name == "w4"), "self test: %s %#x -> %s (%s)" % (name, v, t, why))
        key = {v: k for k, v in va.items() if not (isinstance(k, tuple) and k[1] == "end")}
        found = 0
        for name, v, _, t, why in bm.match(a, b, lst):
            want = vb[key[v]] if key[v] in vb else vb[name.split("+")[0], int(name.split("+")[1])]
            check(t in (want, None), "%s %#x -> %s, not %#x (%s)" % (name, v, t and hex(t), want, why))
            check((t is None) == (name[:3] in same + ("f05",) or name == "w4") or name[:3] in same + ("f05",),
                  "%s: %s" % (name, why))
            found += t is not None
        check(found >= 3 * 17 + 3, "%d found" % found)
        # build_gen: a line whose patched bytes read another word is written again for the new place
        o, n = bm.Elf(a), bm.Elf(b)
        m = bm.Matcher(o, n)
        hand = os.path.join(d, "hand.txt")
        open(hand, "w").write("map %#x %#x by hand\n" % (va["w4"], vb["w4"]))
        ans = {"%x" % v: {"old": v, "new": t, "why": why} for _, v, _, t, why in bm.match(a, b, lst + [("i", va["f02", 3])])}
        mp = bg.Map(o, n, ans, hand)
        at = va["f02", 3]
        orig = o.read(at, 6)
        line = lambda w: (at, orig, b"\x8b\x05" + struct.pack("<i", va[w] - at - 6))  # noqa: E731
        r = bg.convert(o, n, m, mp, "x", [line("w3")])
        now = vb["f02", 3]
        check(r == [(now, n.read(now, 6), b"\x8b\x05" + struct.pack("<i", vb["w3"] - now - 6))], "convert: %r" % (r,))
        check(isinstance(bg.convert(o, n, m, mp, "x", [(at, orig, b"\x8b\x05\x00\x00\x00\x00")]), str),
              "convert: an address that is not in the map")
        check(isinstance(bg.convert(o, n, m, mp, "x", [(va["f05", 4], o.read(va["f05", 4], 5), b"\x90" * 5)]), str),
              "convert: a site that was rewritten")
    print("build_match_selftest: OK (%d addresses found again, the rest refused)" % found)


if __name__ == "__main__":
    main()
