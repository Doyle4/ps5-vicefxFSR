#!/usr/bin/env python3
"""region_check.py - the frame-generation module's region: the size the Frame gen ON launch crash followed (12-18).

The payload (ps5-fg-*.elf) carries the PS5 module (vk.bin, an ELF of type 0xfe18). The loader maps it as one region and
logs it ("module: mprotect whole region A..B"): B - A is the module's PT_LOAD span, rounded out to 16 KiB pages. With
Frame gen ON the game crashed at launch (CE-108255-1) on the builds whose region was 47424 KiB or more (all33, all34
47424, all35 47440) and on none at 47152 KiB or less (cine1 46832, nofx34 47152, all36 46976 KiB). New static data
(a big buffer, a table) moves the line; this check fails above --max-kib (47100 by default) so nothing creeps back.

usage: python3 -I region_check.py <ps5-fg-*.elf | vk.bin> [--max-kib N] [--syms LINK] [--top N]
  --syms LINK  the module's unstripped link (the build leaves /tmp/g6mod/lsfg/llvm-pie.elf): its biggest static
               objects are listed when its zero-fill segment is the module's (the same build); another build's link
               is named and left out. The module itself has no section headers.
exit 0 within the limit, 1 over it, 2 no module in the file (or a file that does not read).
"""
import argparse
import shutil
import struct
import subprocess
import sys

PAGE = 0x4000            # the loader's pages: the logged region is the span rounded out to 16 KiB
PT_LOAD = 1
ET_SCE_DYNAMIC = 0xfe18  # the PS5 module's e_type (vk.bin)
SHT_SYMTAB, SHT_NOBITS = 2, 8
SHF_WRITE, SHF_ALLOC = 1, 2
STT_OBJECT = 1


def elf_type(b, at):
    """e_type of the ELF64 little-endian header at offset at, or None"""
    if len(b) < at + 64 or b[at:at + 4] != b'\x7fELF' or b[at + 4] != 2 or b[at + 5] != 1:
        return None
    return struct.unpack_from('<H', b, at + 16)[0]


def load_segments(b, at):
    """the PT_LOAD segments (vaddr, filesz, memsz) of the ELF64 header at offset at, or None"""
    if elf_type(b, at) is None:
        return None
    phoff, = struct.unpack_from('<Q', b, at + 0x20)
    phentsize, phnum = struct.unpack_from('<HH', b, at + 0x36)
    if phentsize != 56 or not 0 < phnum < 64 or at + phoff + phnum * 56 > len(b):
        return None
    segs = []
    for k in range(phnum):
        t, _fl, _off, va, _pa, fsz, msz, _al = struct.unpack_from('<IIQQQQQQ', b, at + phoff + k * 56)
        if t == PT_LOAD:
            if msz < fsz:
                return None
            segs.append((va, fsz, msz))
    return segs or None


def span(segs):
    """the region the loader maps for these segments: lowest page to the end of the highest, in 16 KiB pages"""
    lo = min(v for v, f, m in segs) & ~(PAGE - 1)
    hi = (max(v + m for v, f, m in segs) + PAGE - 1) & ~(PAGE - 1)
    return hi - lo


def find_module(b):
    """(offset, segments) of the module: the file itself when it is one (vk.bin), else the embedded module with the
    largest span (the payload holds the module raw); None when there is none"""
    if elf_type(b, 0) == ET_SCE_DYNAMIC and load_segments(b, 0):
        return 0, load_segments(b, 0)
    best = None
    i = b.find(b'\x7fELF', 1)
    while i >= 0:
        segs = load_segments(b, i) if elf_type(b, i) == ET_SCE_DYNAMIC else None
        if segs and (best is None or span(segs) > span(best[1])):
            best = (i, segs)
        i = b.find(b'\x7fELF', i + 1)
    return best


def zero_fill(segs):
    """the segments with zero-fill (.bss): the PRX conversion keeps them as the link made them"""
    return sorted(s for s in segs if s[2] > s[1])


def statics(b):
    """(size, kind, name) of every sized data object in an allocated section: bss, data (writable) or ro"""
    shoff, = struct.unpack_from('<Q', b, 0x28)
    shentsize, shnum = struct.unpack_from('<HH', b, 0x3a)
    if shentsize != 64 or shnum == 0 or shoff + shnum * 64 > len(b):
        return []
    sh = [struct.unpack_from('<IIQQQQIIQQ', b, shoff + k * 64) for k in range(shnum)]  # name type flags addr off size link
    out = []
    for s in sh:
        if s[1] != SHT_SYMTAB or s[6] >= shnum:
            continue
        stroff = sh[s[6]][4]
        for j in range(s[5] // 24):
            nm, info, _other, shndx, _value, size = struct.unpack_from('<IBBHQQ', b, s[4] + j * 24)
            if info & 0xf != STT_OBJECT or size == 0 or shndx == 0 or shndx >= min(shnum, 0xff00):
                continue
            sec = sh[shndx]
            if not sec[2] & SHF_ALLOC:
                continue
            kind = 'bss' if sec[1] == SHT_NOBITS else 'data' if sec[2] & SHF_WRITE else 'ro'
            end = b.find(b'\0', stroff + nm)
            out.append((size, kind, b[stroff + nm:end].decode('utf-8', 'replace')))
    out.sort(key=lambda o: (-o[0], o[2]))
    return out


def demangle(names):
    """C++ names as c++filt gives them, when it is there (the names as they are otherwise)"""
    tool = shutil.which('c++filt')
    if not tool or not names:
        return names
    try:
        r = subprocess.run([tool], input='\n'.join(names) + '\n', capture_output=True, text=True, timeout=30)
        got = r.stdout.split('\n')[:len(names)]
        return got if r.returncode == 0 and len(got) == len(names) else names
    except (OSError, subprocess.SubprocessError):
        return names


def main(argv):
    ap = argparse.ArgumentParser(description='the module region against the launch crash line')
    ap.add_argument('elf')
    ap.add_argument('--max-kib', type=int, default=47100)
    ap.add_argument('--syms')
    ap.add_argument('--top', type=int, default=12)
    a = ap.parse_args(argv)
    try:
        b = open(a.elf, 'rb').read()
    except OSError as e:
        print('region: %s does not read (%s)' % (a.elf, e))
        return 2
    m = find_module(b)
    if m is None:
        print('region: no PS5 module (an ELF of type 0x%x) in %s' % (ET_SCE_DYNAMIC, a.elf))
        return 2
    at, segs = m
    region = span(segs)
    kib = region >> 10
    name = a.elf.replace('\\', '/').split('/')[-1]
    if a.syms:
        try:
            lb = open(a.syms, 'rb').read()
            lsegs = load_segments(lb, 0)
        except OSError:
            lb, lsegs = None, None
        if not lsegs:
            print('top statics: %s does not read as an ELF - not listed' % a.syms)
        elif zero_fill(lsegs) != zero_fill(segs):
            print('top statics: %s is another build\'s link (its zero-fill segment differs) - not listed' % a.syms)
        else:
            objs = statics(lb)[:max(a.top, 0)]
            names = demangle([o[2] for o in objs])
            print('top statics (%s, this build\'s link):' % a.syms.replace('\\', '/').split('/')[-1])
            for (size, kind, _n), n in zip(objs, names):
                print('  %9d  %-4s  %s' % (size, kind, n))
    zf = sum(ms - fs for _v, fs, ms in segs) >> 10
    files = sum(fs for _v, fs, _ms in segs) >> 10
    what = '%s: module at +%#x, %d loads, file %d KiB, zero-fill %d KiB' % (name, at, len(segs), files, zf)
    if kib > a.max_kib:
        print('REGION OVER: %s - region %d KiB (%#x) > %d KiB, the Frame gen ON launch crash line' % (
            what, kib, region, a.max_kib))
        return 1
    print('region OK: %s - region %d KiB (%#x), limit %d KiB, %d KiB to spare' % (what, kib, region, a.max_kib,
                                                                                    a.max_kib - kib))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
