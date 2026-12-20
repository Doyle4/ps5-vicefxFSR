"""The timecycle switch's table for the module (tc_switch.h, tclight.inc): a .tctg -> a C header.

usage: python3 -I gen_tc_table_h.py <table.tctg | ""> <out.h>

With no table (an empty first argument) the header holds an empty table: the module then logs that this build has
none and does nothing. The table is a lighting mod's private data: setup.sh writes the header to /tmp only (never into
the tree), and a build for other people (TESTER=1) refuses one.

The .tctg (.3's tools/tc_toggle_table.py), little endian: "TCTG" | u32 1 | u32 count | u32 var table RVA (the Xbox
build's: not compared here, the module checks the var hashes against the PS5's own var table) | 32 B label, then per
entry 16 B: u32 cycle hash | u32 var hash | u16 var index | u8 region | u8 sample | u16 mod half | u16 game half.
"""
import hashlib
import os
import struct
import sys

VAR_COUNT, REGIONS, SAMPLES, MAX_CYCLES = 1407, 2, 13, 64


def fail(msg):
    sys.exit("gen_tc_table_h.py: " + msg)


def main():
    if len(sys.argv) != 3:
        fail("usage: gen_tc_table_h.py <table.tctg | \"\"> <out.h>")
    src, out = sys.argv[1], sys.argv[2]
    lines = ["/* made by native/m3b3/gen_tc_table_h.py: the timecycle switch's table (tclight.inc). PRIVATE when it holds",
             " * entries: a lighting mod's data, never in a release or the public repository. */", "#pragma once"]
    if not src:
        lines += ["#define TC_TAB_PRESENT 0", '#define TC_TAB_LABEL ""', '#define TC_TAB_SHA ""',
                  "static const tc_entry k_tc_entries[1] = {};", "static const uint32_t k_tc_cycles[1] = {};",
                  "static const tc_var k_tc_vars[1] = {};",
                  "static const tc_table k_tc_table = {TC_TAB_LABEL, k_tc_entries, 0, k_tc_cycles, 0, k_tc_vars, 0};"]
        open(out, "w", newline="\n").write("\n".join(lines) + "\n")
        print("tc table: none (empty)")
        return
    b = open(src, "rb").read()
    if b[:4] != b"TCTG" or struct.unpack_from("<I", b, 4)[0] != 1:
        fail("%s: not a timecycle switch table (TCTG, version 1)" % src)
    count = struct.unpack_from("<I", b, 8)[0]
    if 48 + 16 * count != len(b) or count == 0:
        fail("%s: %d entries in %d bytes" % (src, count, len(b)))
    label = b[16:48].rstrip(b"\0").decode("ascii", "replace")
    if not label or any(c in label for c in '"\\') or not label.isprintable():
        fail("%s: a label the header cannot hold: %r" % (src, label))
    sha = hashlib.sha256(b).hexdigest()[:16]
    cycles, cyc_of, var_hash, ents = [], {}, {}, []
    for i in range(count):
        c, vh, vi, r, s, mh, gh = struct.unpack_from("<IIHBBHH", b, 48 + 16 * i)
        if vi >= VAR_COUNT or r >= REGIONS or s >= SAMPLES:
            fail("entry %d outside the store: var %d region %d sample %d" % (i, vi, r, s))
        if var_hash.setdefault(vi, vh) != vh:
            fail("entry %d: var %d has two hashes (%#x, %#x)" % (i, vi, var_hash[vi], vh))
        if c not in cyc_of:
            cyc_of[c] = len(cycles)
            cycles.append(c)
        if len(cycles) > MAX_CYCLES:
            fail("more than %d cycles" % MAX_CYCLES)
        if mh == gh:
            fail("entry %d: the mod's half is the game's (%#06x)" % (i, mh))
        ents.append((vi, cyc_of[c], r << 4 | s, mh, gh))
    lines += ["#define TC_TAB_PRESENT 1", '#define TC_TAB_LABEL "%s"' % label, '#define TC_TAB_SHA "%s"' % sha,
              "/* %s: %d values, %d cycles, %d vars */" % (os.path.basename(src), count, len(cycles), len(var_hash)),
              "static const uint32_t k_tc_cycles[%d] = {" % len(cycles)]
    for k in range(0, len(cycles), 8):
        lines.append("    " + " ".join("0x%08xu," % c for c in cycles[k:k + 8]))
    lines += ["};", "static const tc_var k_tc_vars[%d] = {" % len(var_hash)]
    vs = sorted(var_hash.items())
    for k in range(0, len(vs), 6):
        lines.append("    " + " ".join("{%d, 0x%08xu}," % v for v in vs[k:k + 6]))
    lines += ["};", "static const tc_entry k_tc_entries[%d] = {" % count]
    for k in range(0, count, 5):
        lines.append("    " + " ".join("{%d, %d, 0x%02x, 0x%04x, 0x%04x}," % e for e in ents[k:k + 5]))
    lines += ["};",
              "static const tc_table k_tc_table = {TC_TAB_LABEL, k_tc_entries, %du, k_tc_cycles, %du, k_tc_vars, %du};"
              % (count, len(cycles), len(var_hash))]
    open(out, "w", newline="\n").write("\n".join(lines) + "\n")
    print("tc table: %s (sha %s) %d values, %d cycles, %d vars -> %s" % (label, sha, count, len(cycles), len(var_hash), out))


main()
