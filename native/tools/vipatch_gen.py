"""A player's patch file (the PS Patch System's XML, VI-Patch's for one) moved to another game build (PC only).

It reads the file you have, looks every place up again in the new eboot with build_match.py, and writes a file for the
new version with the entries that are proven. The rules are build_gen.py's, the same as for the built-in patches: every
line's site is found again exactly once, the new eboot has the same instructions there, and every address the new bytes
name is found too and written again. An entry with one line that is not proven is left out whole, with the reason.

build_gen.py's rule about structure fields holds here too: an entry whose own code reads one nobody compared is left out.

The result is PRIVATE: another author's patches with the game's own offsets. Never in this repository or a release.

usage: python vipatch_gen.py OLD.elf NEW.elf IN.xml --hand build_0103_hand.txt --hand vipatch_0103_hand.txt
              --ver 01.003.001 --out OUT.xml [--ids PPSA38500,PPSA01547] [--skip "Name"]... [--jobs N]
A line rewritten by hand names its entry as xml:No-criminal-profile (all but letters and digits of the name is a dash).
Needs capstone and numpy.
"""
import argparse, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_match as bm  # noqa: E402
import build_gen as bg  # noqa: E402

BASE = 0x400000



class Old(bm.Elf):
    """the old eboot with the padding after its code empty, as a game's own file has it (a dump of a package with
    patches of its own can hold code there)"""
    pads = ()

    def own(self, va):
        return any(lo <= va < hi for lo, hi, _ in self.pads)

    def off(self, va, n=1):
        return None if self.own(va) else super().off(va, n)

    def seg(self, va):
        return None if self.own(va) else super().seg(va)


def slug(name):
    return re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-")


def entries(text):
    for m in re.finditer(r"<Metadata\b([^>]*)>(.*?)</Metadata>", text, re.S):
        lines = re.findall(r'<Line\s+Type="([^"]*)"\s+Address="([^"]*)"\s+Value="([^"]*)"\s*/>', m[2])
        yield m, re.search(r'\bName="([^"]*)"', m[1])[1], [(t, int(a, 16) - BASE, v) for t, a, v in lines]


def original(o, va, n):
    """what the old eboot has there; past the code's last byte the padding is zero"""
    return b"".join(o.read(x, 1) if o.off(x, 1) is not None else b"\0" for x in range(va, va + n))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("old"), ap.add_argument("new"), ap.add_argument("xml")
    for x in ("--ver", "--out"):
        ap.add_argument(x, required=True)
    ap.add_argument("--hand", action="append", required=True)
    ap.add_argument("--ids", default="PPSA38500,PPSA01547")
    ap.add_argument("--skip", action="append", default=[])
    ap.add_argument("--jobs", type=int, default=6)
    a = ap.parse_args()
    text = open(a.xml, encoding="utf-8").read()
    o, n = Old(a.old), bm.Elf(a.new)
    m = bm.Matcher(o, n)
    mp = bg.Map(o, n, {}, a.hand[0])
    for h in a.hand[1:]:
        more = bg.Map(o, n, {}, h)
        mp.pairs.update(more.pairs), mp.why.update(more.why), mp.lines.update(more.lines)
        mp.fields.update(more.fields)
        mp.checked |= more.checked
        mp.pads += more.pads
    o.pads = [p for p in mp.pads if p[0] >= 0x8000000]
    o.t1 = min([o.t1] + [p[0] for p in o.pads])  # build_gen's operands() reads the padding as code from here on
    known = os.path.join(HERE, "..", "one", "game_build_%s.h" % "".join(a.ver.split(".")[:2]))  # what the mod uses there
    if os.path.exists(known):
        for w, x in re.findall(r"^    \{(0x[0-9a-f]+)u, (0x[0-9a-f]+)u\}, /\*", open(known, encoding="utf-8").read(), re.M):
            mp.pairs.setdefault(int(w, 16), int(x, 16))
    todo, todo_vas = [], set()
    ents = []
    for em, name, lines in entries(text):
        if name in a.skip:
            ents.append((em, name, None, "left out as asked"))
            continue
        if any(t != "bytes" for t, _, _ in lines):
            ents.append((em, name, None, "a line that is not of the bytes type"))
            continue
        ls = [(va, original(o, va, len(v) // 2), bytes.fromhex(v)) for _, va, v in lines]
        ents.append((em, name, ls, ""))
        want = [va for va, _, _ in ls]
        for which in (1, 2):
            for op in bg.operands(o, m, [(l[0], l[which]) for l in ls]):
                want += [op.target, op.insn]
        for va, _, _ in ls:
            s = bg.insn_start(o, m, va) if o.seg(va) == "text" else None
            want += [s] if s is not None else []
        for va in want:
            if mp(va) is None and va not in todo_vas and 0 < va < o.end:
                todo_vas.add(va)
                todo.append((slug(name), va))
    print("%d entries, %d places to look up" % (len(ents), len(todo)), flush=True)
    for name, va, seg, now, why in bm.match(a.old, a.new, todo, jobs=a.jobs):
        if now is not None:
            mp.pairs[va], mp.why[va] = now, why
        else:
            print("  not found: %-28s %#x (%s): %s" % (name, va, seg, why))
    out, good = [], 0
    for em, name, ls, why in ents:
        if ls is None:
            print("- %-32s %s" % (name, why))
            continue
        r = bg.convert(o, n, m, mp, "xml:" + slug(name), ls)
        if isinstance(r, str):
            print("- %-32s %s" % (name, r))
            continue
        room = any(lo <= va < hi for va, _, _ in ls for lo, hi, _ in mp.pads)
        fields = bg.own_code(o, m, ls, mp.pads)[0]
        print("+ %-32s %d lines%s%s" % (name, len(r), ", own code" if room else "",
                                        ", %d fields checked" % len(fields) if fields else ""))
        head = re.sub(r'AppVer="[^"]*"', 'AppVer="%s"' % a.ver, em[1])
        body = "".join('      <Line Type="bytes" Address="0x%08x" Value="%s" />\n' % (va + BASE, p.hex()) for va, _, p in r)
        out.append("  <Metadata%s>\n    <PatchList>\n%s    </PatchList>\n  </Metadata>\n" % (head, body))
        good += 1
    ids = "".join("    <ID>%s</ID>\n" % i for i in a.ids.split(","))
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?>\n<Patch>\n  <TitleID>\n%s  </TitleID>\n%s</Patch>\n' % (ids, "".join(out)))
    print("%d of %d entries written to %s" % (good, len(ents), a.out))


if __name__ == "__main__":
    main()
