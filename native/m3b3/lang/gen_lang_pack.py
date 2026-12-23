"""lang/<name>.json -> lang/<name>.bin, the menu's language pack (menu_lang.h reads it; the payload writes it to /data).

The words: "strings" is a list of [English text, translation], the English as menu_draw.h and the pages have it (its case
does not matter, a row's two help lines are one text with a line break), "patterns" the same for texts put together at
run time ("{}" any text, "{d}" digits). The glyphs: every character the translations use, at three sizes beside the menu's
own fonts, 4-bit coverage as in menu_font.h. Chinese from Droid Sans Fallback (Apache License 2.0, third_party/
droid-sans-fallback), what it has not got from DejaVu Sans Bold. A character only the helps use (an English text of two
lines, or a sentence) is there at their size only. Run where PIL and the fonts exist (WSL):
    python3 native/m3b3/lang/gen_lang_pack.py zh-Hans <DroidSansFallback.ttf> [DejaVu fonts-dir]
    python3 native/m3b3/lang/gen_lang_pack.py --words zh-Hans     (no fonts: new words from the characters the .bin has)
    python3 native/m3b3/lang/gen_lang_pack.py --check zh-Hans     (needs neither: the .bin's words are the .json's)
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
# (the menu font's size, the size drawn): an ideograph fills its box, a capital 0.73 of it - a little smaller sits level
FACES = [(42, 39), (30, 28), (27, 26)]


def fnv64(b):
    h = 14695981039346656037
    for c in b:
        h = ((h ^ c) * 1099511628211) & 0xffffffffffffffff
    return h


def lower(s):
    return bytes(c + 32 if 65 <= c <= 90 else c for c in s.encode('utf-8'))


def has(font, ch):
    return bytes(font.getmask(ch)) != bytes(font.getmask('\U000f0000'))  # not the font's box for what it has not got


PIECE = 128 << 10  # menu_lang.h LANG_PIECE: read in blocks of this; no glyph crosses from one into the next


def is_help(en):
    return '\n' in en or en.rstrip().endswith(('.', ':'))


def check(name):
    src = json.load(open(os.path.join(HERE, name + '.json'), encoding='utf-8'))
    b = open(os.path.join(HERE, name + '.bin'), 'rb').read()
    nindex, npat, o_index, o_pat, o_text = (struct.unpack_from('<I', b, k)[0] for k in (24, 28, 40, 44, 48))

    def at(o):
        return b[o_text + o:b.index(b'\0', o_text + o)].decode('utf-8')

    have = {(h, n): at(t) for h, n, t in (struct.unpack_from('<QII', b, o_index + 16 * i) for i in range(nindex))}
    want = {(fnv64(lower(en)), len(en.encode('utf-8'))): to for en, to in src['strings']}
    pats = [[at(o) for o in struct.unpack_from('<II', b, o_pat + 8 * i)] for i in range(npat)]
    if len(src['strings']) != len(want) or have != want or pats != src['patterns']:
        sys.exit(name + '.bin is not made from ' + name + '.json as it is now: run gen_lang_pack.py')
    print('%s.bin holds the %d texts and %d patterns of %s.json' % (name, nindex, npat, name))


def packed(name):
    """the characters the .bin as it is now has: (the menu font's size, character) -> (w, h, x, y, advance, coverage)"""
    b = open(os.path.join(HERE, name + '.bin'), 'rb').read()
    nfaces, o_faces, o_glyphs, o_bits = (struct.unpack_from('<I', b, k)[0] for k in (16, 32, 36, 56))
    have = {}
    for i in range(nfaces):
        px, first, n = struct.unpack_from('<III', b, o_faces + 12 * i)
        for k in range(first, first + n):
            cp, w, h, x, y, adv, off = struct.unpack_from('<IhhhhfI', b, o_glyphs + 20 * k)
            have[px, chr(cp)] = (w, h, x, y, adv, b[o_bits + off:o_bits + off + (w * h + 1) // 2])
    return have


def main():
    if sys.argv[1] == '--check':
        return check(sys.argv[2])
    words = sys.argv[1] == '--words'
    if words:
        name = sys.argv[2]
        have = packed(name)
    else:
        from PIL import Image, ImageDraw, ImageFont
        name, droid = sys.argv[1], sys.argv[2]
        dejavu = os.path.join(sys.argv[3] if len(sys.argv) > 3 else '/usr/share/fonts/truetype/dejavu',
                              'DejaVuSans-Bold.ttf')
    src = json.load(open(os.path.join(HERE, name + '.json'), encoding='utf-8'))
    text, index, seen = bytearray(b'\0'), [], {}

    def put(s):
        o = len(text)
        text.extend(s.encode('utf-8') + b'\0')
        return o

    for en, to in src['strings']:
        k = lower(en)
        if k in seen:
            sys.exit('twice in the list: %r' % en)
        seen[k] = to
        index.append((fnv64(k), len(k), put(to)))
    index.sort()
    if len({h for h, _, _ in index}) != len(index):
        sys.exit('two texts have the same hash')
    pats = [(put(en), put(to)) for en, to in src['patterns']]
    for en, to in src['patterns']:
        if en.replace('{d}', '{}').count('{}') != to.replace('{d}', '{}').count('{}'):
            sys.exit('a pattern with another number of slots: %r' % en)

    both = src['strings'] + src['patterns']
    base = set(map(chr, range(33, 127))) - {' '}
    every = sorted({c for _, t in both for c in t} - {'\n', ' '} | base)
    names = sorted({c for e, t in both if not is_help(e) for c in t} - {'\n', ' '} | base)
    glyphs, bits, faces = [], bytearray(), []
    for px, draw in FACES:
        first = len(glyphs)
        if words:
            for ch in [' '] + (every if px == FACES[-1][0] else names):
                if (px, ch) not in have:
                    sys.exit('not in the pack at size %d: %r (U+%04X) - it needs the fonts' % (px, ch, ord(ch)))
                w, h, x, y, adv, cov = have[px, ch]
                off = 0
                if cov:
                    if len(bits) // PIECE != (len(bits) + len(cov) - 1) // PIECE:
                        bits.extend(bytes(-len(bits) % PIECE))
                    off = len(bits)
                    bits.extend(cov)
                glyphs.append(struct.pack('<IhhhhfI', ord(ch), w, h, x, y, adv, off))
            faces.append(struct.pack('<III', px, first, len(glyphs) - first))
            continue
        f_zh, f_la = ImageFont.truetype(droid, draw), ImageFont.truetype(dejavu, px)
        ascent = f_la.getmetrics()[0]  # menu_font.h's pen: left, ascender - both on DejaVu's baseline
        for ch in [' '] + (every if px == FACES[-1][0] else names):
            font = f_la if ord(ch) < 0x250 or not has(f_zh, ch) else f_zh
            if not has(font, ch):
                sys.exit('no glyph for %r (U+%04X)' % (ch, ord(ch)))
            pad = px
            im = Image.new('L', (4 * px, 4 * px), 0)
            ImageDraw.Draw(im).text((pad, pad + ascent), ch, font=font, fill=255, anchor='ls')
            ink = im.point(lambda v: 255 if v >= 9 else 0).getbbox()
            w, h, x, y = 0, 0, 0, 0
            off = 0
            if ink:
                c = im.crop(ink)
                w, h = c.size
                x, y = ink[0] - pad, ink[1] - pad
                p = [min(15, (v + 8) // 17) for v in c.tobytes()] + [0]
                if len(bits) // PIECE != (len(bits) + (w * h + 1) // 2 - 1) // PIECE:
                    bits.extend(bytes(-len(bits) % PIECE))
                off = len(bits)
                bits.extend(p[i] | (p[i + 1] << 4) for i in range(0, w * h, 2))
            glyphs.append(struct.pack('<IhhhhfI', ord(ch), w, h, x, y, font.getlength(ch), off))
        faces.append(struct.pack('<III', px, first, len(glyphs) - first))

    parts, at = [], []
    pos = 64
    for blob in (b''.join(faces), b''.join(glyphs), b''.join(struct.pack('<QII', *i) for i in index),
                 b''.join(struct.pack('<II', *p) for p in pats), bytes(text), bytes(bits)):
        fill = -pos % 8
        parts.append(b'\0' * fill + blob)
        at.append(pos + fill)
        pos += fill + len(blob)
    body = b''.join(parts)
    s = 2166136261
    for c in body:
        s = ((s ^ c) * 16777619) & 0xffffffff
    head = struct.pack('<8s14I', b'VFXLANG1', 64 + len(body), s, len(faces), len(glyphs), len(index), len(pats),
                       at[0], at[1], at[2], at[3], at[4], len(text), at[5], len(bits))
    out = os.path.join(HERE, name + '.bin')
    open(out, 'wb').write(head + body)
    print('wrote %s: %d bytes, %d texts, %d patterns, %d characters, %d of them at all %d sizes (%d bytes of coverage)' %
          (out, 64 + len(body), len(index), len(pats), len(every) + 1, len(names) + 1, len(faces), len(bits)))


main()
