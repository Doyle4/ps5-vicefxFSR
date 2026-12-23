"""List every address of the game the sources use, for build_match.py: the constants of the loader and the module, the
lines of the built-in game patches, and (with the old eboot) every address an instruction in the original or the patched
bytes names. One "name va" a line. The addresses are the ones of 01.002.001, base 0: what the sources call them by on
every game build (native/one/game_build.h).

usage: python -I native/tools/build_addrs.py [--elf OLD.elf] > addrs.txt
"""
import argparse, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
HERE = os.path.dirname(os.path.abspath(__file__))
NATIVE = os.path.dirname(HERE)

# the files with addresses, and lines of them that hold other numbers (hashes, packet words, a zip header)
FILES = """one/ps5fg.c one/fingerprint.h one/patches.inc one/user_patches.inc one/seriess.inc one/seriess_build.h one/ssk_build.h
one/gfxtab_build.h one/gfxprobe_build.h one/gfxtext.h one/look_rows.h one/stab_rows.h one/trainer_rows.h one/inputs_report.inc
m2r/m2inj.c m2r/reg_shared.h m2r/stage_shared.h m3b3/m3b3c.c m3b3/dcbprobe.inc m3b3/gfxset.inc m3b3/gfxset_rows.h
m3b3/lod_bias.inc m3b3/lookfx.inc m3b3/loop_label_inline.inc m3b3/lsfg_test.cpp m3b3/menu.inc m3b3/menu_draw.h m3b3/mvfg.inc
m3b3/mvview.inc m3b3/stab.inc m3b3/tc_switch.h m3b3/tclight.inc m3b3/trainer.inc m3b3/upscale_live.inc m3b3/volres.h
m3b3/fsr4/wl_subject.h""".split()
NOT = {0x21BC3BF, 0xFBDF06, 0x6B0000, 0x1FE0000}  # words of the UI layer's descriptor
EXTRA = {0x1050: "TR_VA_LOCK_FN", 0x1000: "TR_VA_UNLOCK_FN"}  # below LO
SKIP = {"gfxtext.h": r"^\s*\{0x\w+, \"", "lsfg_test.cpp": r"^\s*0x00040986u",
        "loop_label_inline.inc": r".", "trainer.inc": r"g_tr_qw|holds", "wl_subject.h": r"^\s*\{0x\w+, \{",
        "trainer_rows.h": r"^\s*\{0x\w+u?, \d+, \{|^#define TR_THUNK_HEAD|HASH|, 0x\w+u?\}, /\* SET_RAIN",
        "user_patches.inc": r"UP_WEATHER_HOOK"}
XML_BASE = {"user_patches.inc": r"^\s*0x0[46a8]\w{6}u,", "patches.inc": r"GP_STEP_SITE|GP_ALTS"}  # base 0x400000 there
LO, HI = 0x20000, 0xE7C8000
# our own places in the zeros after the segments: the hand file says where they are in a build
OURS = [(0x8F69300, 0x8F6C000), (0x9EC8F00, 0x9ECC000), (0xE7C54F0, 0xE7C8000)]


def constants():
    out = dict(EXTRA)
    for f in FILES:
        b = os.path.basename(f)
        s = open(os.path.join(NATIVE, f), encoding="utf-8", errors="replace").read()
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group().count("\n"), s, flags=re.S)
        s = re.sub(r"//[^\n]*", "", s)
        n = 0
        for l in s.split("\n"):
            if b in SKIP and re.search(SKIP[b], l):
                continue
            base = 0x400000 if b in XML_BASE and re.search(XML_BASE[b], l) else 0
            d = re.match(r"\s*#\s*define\s+(\w+)", l)
            for m in re.finditer(r"0x0*([0-9a-fA-F]{5,8})[uUlL]*\b", l):
                v = int(m[1], 16) - base
                if not LO <= v < HI or not v & 0xFFFFF or not v & (v + 1) or not v & (v - 1) or v in NOT:
                    continue
                if v not in out or d and "#" in out[v]:
                    n += 1
                    out[v] = d[1] if d else "%s#%d" % (b.split(".")[0], n)
    return out


# the places whose bytes the sources compare before they write: (name, address, length)
SITES = [("GT_SITE", 0x51D2055, 8), ("GT_BLOCK", 0x51D2482, "GT_BLOCK_LEN"), ("GX_SITE", 0x1F6B340, 8),
         ("GQ_SITE 0", 0x52C9F71, "GQ_SITE_LEN"), ("GQ_SITE 1", 0x52F0B82, "GQ_SITE_LEN"), ("GPB_SITE", 0x3F741B9, 6),
         ("SS_KEYTEST_SITE", 0x3F72D02, 5), ("SS_CTX", 0x3F72D18, 10), ("LK_VA_SITE", 0x64B3F68, 18),
         ("STAB_VA_TAB0", 0x51D207E, 13), ("STAB_VA_TAB1", 0x51D210F, 13), ("STAB_VA_COLLECT", 0x52BEE60, 20),
         ("STAB_VA_VISIT", 0x52C0010, 17), ("STAB_VA_TEXT", 0x1F6B348, 18), ("TR_VA_SCRIPT_CALL", 0x124F2D0, 17),
         ("TR_VA_GGT", 0x6BC4590, 14), ("TR_VA_SEASON_SET", 0x53BACD0, 27), ("TR_VA_LOCK_FN", 0x1050, 16),
         ("TR_VA_UNLOCK_FN", 0x1000, 16), ("TR_VA_SPAWN_FN", 0x5378380, 32), ("TR_VA_SPAWN_RD", 0x5378488, 7),
         ("TR_VA_SPAWN_WR", 0x53785B1, 7), ("GP_TAA2U_RES_RVA", 0x62EADC0, 18), ("GP_PSSR_RES_RVA", 0x62E6BC5, 11)]


def sites():
    s = open(os.path.join(NATIVE, "one", "gfxtab_build.h"), encoding="utf-8").read()
    for name, va, n in SITES:
        yield name, va, n if isinstance(n, int) else int(re.search(r"#define %s (\w+?)u?\b" % n, s)[1], 0)


def game_patches():
    """[(id, name, [(va, original, patched)])], from the generated table"""
    s = open(os.path.join(NATIVE, "one", "game_patches.h"), encoding="utf-8").read()
    arr = {m[1]: bytes(int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", m[2]))
           for m in re.finditer(r"gp_([on]\d+_\d+)\[\] = \{([^}]*)\}", s)}
    lines = {}
    for m in re.finditer(r"\{0x([0-9a-f]{8}), (\d+), gp_o(\d+)_(\d+)", s):
        o, n = arr["o%s_%s" % (m[3], m[4])], arr["n%s_%s" % (m[3], m[4])]
        assert len(o) == len(n) == int(m[2])
        lines.setdefault(int(m[3]), []).append((int(m[1], 16) - 0x400000, o, n))
    return [(i, n, lines[int(k)]) for i, n, c, k in re.findall(r'\{"([\w-]+)", "([^"]*)", (\d+), gp_l(\d+)\}', s)]


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", help="the old eboot: also the addresses the patches' instructions name")
    a = ap.parse_args()
    out = constants()
    pats = game_patches()
    for pid, _, lines in pats:
        for k, (va, _, _) in enumerate(lines):
            out.setdefault(va, "%s:%d" % (pid, k))
    if a.elf:
        import build_match as bm
        import build_gen
        e = bm.Elf(a.elf)
        m = bm.Matcher(e, e)
        for pid, _, lines in pats:
            for which in (1, 2):
                for op in build_gen.operands(e, m, [(l[0], l[which]) for l in lines]):
                    if LO <= op.target < HI:
                        out.setdefault(op.target, "%s:%d%s" % (pid, op.line, "op"[which - 1]))
                    if LO <= op.insn < HI:
                        out.setdefault(op.insn, "%s:%d@" % (pid, op.line))
    for v, n in sorted(out.items()):
        if any(lo <= v < hi for lo, hi in OURS):
            continue  # nothing of the game is there to find again
        print("%-34s %#x" % (n.replace("#", "."), v))
