"""Self-test for region_check.py (12-18): synthetic payloads and links with KNOWN segments and symbols.
usage: python3 -I tests/region_check_selftest.py <region_check.py> <empty dir>
"""
import os
import shutil
import struct
import subprocess
import sys

TOOL, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
checks = failed = 0


def check(ok, what):
    global checks, failed
    checks += 1
    if not ok:
        failed += 1
        print('FAIL', what)


def elf(etype, segs, sections=None):
    """an ELF64 little-endian file: PT_LOAD segments (vaddr, filesz, memsz) and, optionally, section headers
    [(name, type, flags, data bytes, link)] with a .shstrtab added last"""
    ph = b''.join(struct.pack('<IIQQQQQQ', 1, 6, 0, v, v, f, m, 0x4000) for v, f, m in segs)
    body = bytearray(64 + len(ph))
    shoff = shnum = shstrndx = 0
    if sections:
        names = b'\0' + b''.join(n.encode() + b'\0' for n, *_ in sections) + b'.shstrtab\0'
        offs = []
        for _n, _t, _f, data, _l in sections:
            while len(body) % 8:
                body.append(0)
            offs.append(len(body))
            body += data
        stroff = len(body)
        body += names
        while len(body) % 8:
            body.append(0)
        shoff = len(body)
        hdrs = [b'\0' * 64]
        pos = 1
        for (n, t, f, data, link), off in zip(sections, offs):
            size = len(data) if t != 8 else 0x10000
            hdrs.append(struct.pack('<IIQQQQIIQQ', pos, t, f, 0, off, size, link, 0, 8, 24 if t == 2 else 0))
            pos += len(n) + 1
        hdrs.append(struct.pack('<IIQQQQIIQQ', pos, 3, 0, 0, stroff, len(names), 0, 0, 1, 0))
        body += b''.join(hdrs)
        shnum, shstrndx = len(hdrs), len(hdrs) - 1
    struct.pack_into('<4sBBBB8xHHIQQQIHHHHHH', body, 0, b'\x7fELF', 2, 1, 1, 0, etype, 0x3e, 1, 0, 64, shoff, 0,
                     64, 56, len(segs), 64, shnum, shstrndx)
    body[64:64 + len(ph)] = ph
    return bytes(body)


def run(path, *args):
    r = subprocess.run([sys.executable, '-I', TOOL, path] + list(args), capture_output=True, text=True)
    return r.returncode, r.stdout


def put(name, data):
    p = os.path.join(OUT, name)
    with open(p, 'wb') as f:
        f.write(data)
    return p


# the module: code at 0, zero-fill at 0x4000 (filesz 0x10, memsz 0x3ff0), a last segment ending at 0x8010 -> 48 KiB
MOD_SEGS = [(0x0, 0x1000, 0x1000), (0x4000, 0x10, 0x3ff0), (0x8008, 0x8, 0x8)]
module = elf(0xfe18, MOD_SEGS)
small = elf(0xfe18, [(0x0, 0x100, 0x100)])                  # a smaller module-typed blob: not the one
other = elf(3, [(0x0, 0x100000, 0x100000)])                  # a bigger ELF of another type: not a module
payload = elf(2, [(0x400000, 0x200, 0x200)]) + b'\xcc' * 300 + small + b'\0' * 13 + other + b'\0' * 7 + module

# 1. the region: the largest embedded module's span in 16 KiB pages; the limit is inclusive
p = put('ps5-fg-t.elf', payload)
rc, out = run(p, '--max-kib', '48')
check(rc == 0 and 'region 48 KiB (0xc000)' in out and '0 KiB to spare' in out, 'payload at the limit: %d %r' % (rc, out))
check('3 loads' in out and 'zero-fill 15 KiB' in out, 'loads / zero-fill: %r' % out)
rc, out = run(p, '--max-kib', '47')
check(rc == 1 and out.strip().splitlines()[-1].startswith('REGION OVER') and '48 KiB (0xc000) > 47 KiB' in out,
      'payload over: %d %r' % (rc, out))
rc, out = run(p)
check(rc == 0 and 'limit 47100 KiB, 47052 KiB to spare' in out, 'default limit: %r' % out)

# 2. vk.bin: the file is the module itself (it embeds no other)
rc, out = run(put('vk.bin', module), '--max-kib', '48')
check(rc == 0 and 'module at +0x0' in out and 'region 48 KiB' in out, 'bare module: %r' % out)

# 3. rounding: an unaligned start goes down, an unaligned end goes up
rc, out = run(put('vk2.bin', elf(0xfe18, [(0x5000, 0x10, 0x10), (0x9000, 0x0, 0x1001)])))
check(rc == 0 and 'region 32 KiB (0x8000)' in out, 'rounding 0x4000..0xc000 + one page: %r' % out)

# 4. no module: exit 2
rc, out = run(put('plain.elf', elf(2, [(0x0, 0x100, 0x100)]) + other))
check(rc == 2 and 'no PS5 module' in out, 'no module: %d %r' % (rc, out))
rc, out = run(os.path.join(OUT, 'missing.elf'))
check(rc == 2 and 'does not read' in out, 'missing file: %d %r' % (rc, out))


# 5. the link's symbols: objects in .bss / .data / .rodata by size; functions, empty, undefined and non-alloc left out
def sym(name_off, info, shndx, size):
    return struct.pack('<IBBHQQ', name_off, info, 0, shndx, 0, size)


strtab = b'\0big_bss\0mid_ro\0small_data\0a_func\0empty\0undef\0note\0_ZZ11f4_flk_dumpvE1b\0'
o = {n: strtab.index(n.encode() + b'\0') for n in
     ('big_bss', 'mid_ro', 'small_data', 'a_func', 'empty', 'undef', 'note', '_ZZ11f4_flk_dumpvE1b')}
# section indexes: 1 .text, 2 .rodata, 3 .data, 4 .bss, 5 .comment (not alloc), 6 .symtab, 7 .strtab
symtab = (sym(0, 0, 0, 0) + sym(o['big_bss'], 0x11, 4, 0x3000) + sym(o['mid_ro'], 0x11, 2, 0x200) +
          sym(o['small_data'], 0x01, 3, 0x100) + sym(o['a_func'], 0x12, 1, 0x5000) + sym(o['empty'], 0x11, 4, 0) +
          sym(o['undef'], 0x11, 0, 0x9000) + sym(o['note'], 0x11, 5, 0x8000) +
          sym(o['_ZZ11f4_flk_dumpvE1b'], 0x01, 4, 0x2000))
SECS = [('.text', 1, 6, b'\x90' * 16, 0), ('.rodata', 1, 2, b'r' * 16, 0), ('.data', 1, 3, b'd' * 16, 0),
        ('.bss', 8, 3, b'', 0), ('.comment', 1, 0, b'c' * 8, 0), ('.symtab', 2, 0, symtab, 7),
        ('.strtab', 3, 0, strtab, 0)]
# the link: the module's segments less its last one (the PRX conversion adds one), the same zero-fill
link = put('llvm-pie.elf', elf(3, MOD_SEGS[:2], SECS))
rc, out = run(p, '--max-kib', '48', '--syms', link)
lines = out.splitlines()
want = [('12288', 'bss', 'big_bss'), ('8192', 'bss', 'f4_flk_dump()::b'), ('512', 'ro', 'mid_ro'),
        ('256', 'data', 'small_data')]
got = [tuple(l.split(None, 2)) for l in lines[1:-1]]
check(rc == 0 and "this build's link" in lines[0] and lines[-1].startswith('region OK'), 'same link: %r' % out)
dm = subprocess.run(['c++filt'], input='_ZZ11f4_flk_dumpvE1b\n', capture_output=True, text=True).stdout.strip() \
    if shutil.which('c++filt') else '_ZZ11f4_flk_dumpvE1b'
want[1] = ('8192', 'bss', dm)
check(got == want, 'top statics in order, functions / empty / undefined / non-alloc left out: %r' % got)
rc, out = run(p, '--max-kib', '48', '--syms', link, '--top', '2')
check(len(out.splitlines()) == 4, '--top 2: %r' % out)
rc, out = run(p, '--max-kib', '47', '--syms', link)
check(rc == 1 and 'big_bss' in out and out.splitlines()[-1].startswith('REGION OVER'), 'over, with the list: %r' % out)

# 6. another build's link: its zero-fill differs - named, not listed
other_link = put('old-pie.elf', elf(3, [(0x0, 0x1000, 0x1000), (0x4000, 0x10, 0x4ff0)], SECS))
rc, out = run(p, '--max-kib', '48', '--syms', other_link)
check(rc == 0 and "another build's link" in out and 'big_bss' not in out, 'another link: %r' % out)
rc, out = run(p, '--max-kib', '48', '--syms', os.path.join(OUT, 'no-such.elf'))
check(rc == 0 and 'does not read' in out, 'missing link: %r' % out)

print('region_check_selftest: %d checks, %d failed' % (checks, failed))
sys.exit(1 if failed else 0)
