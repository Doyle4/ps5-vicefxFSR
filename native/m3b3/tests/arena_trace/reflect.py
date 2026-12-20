# SPIR-V descriptor reflection: prints "binding <set> <binding> <vk type> <count>" and "push <bytes>"
import struct, sys
w = open(sys.argv[1], 'rb').read(); w = struct.unpack('<%dI' % (len(w) // 4), w)
i = 5; ins = []
while i < len(w):
    n = w[i] >> 16; ins.append((w[i] & 0xffff, w[i + 1:i + n])); i += n
dec, types, consts, blocks = {}, {}, {}, {}
for op, a in ins:
    if op == 71: dec.setdefault(a[0], {})[a[1]] = a[2] if len(a) > 2 else 1
    elif op == 43: consts[a[1]] = a[2]
    elif op in (25, 26, 27, 28, 29, 30, 32): types[a[0] if op != 32 else a[0]] = (op, a)
for op, a in ins:
    if op == 59:
        rt, rid, sc = a[0], a[1], a[2]
        if sc == 9: print('push 256'); continue
        d = dec.get(rid, {})
        if 34 not in d: continue
        t = types[rt][1][2]; cnt = 1
        while types[t][0] in (28, 29):
            ta = types[t][1]; cnt = consts.get(ta[2], 1) if types[t][0] == 28 else 1; t = ta[1]
        top, ta = types[t]
        if top == 25:
            dim, sampled = ta[2], ta[6]
            vk = (4 if sampled == 1 else 5) if dim == 5 else (2 if sampled == 1 else 3)
        elif top == 26: vk = 0
        elif top == 27: vk = 1
        elif top == 30: vk = 7 if (sc == 12 or 3 in dec.get(t, {})) else 6
        else: raise SystemExit('type %d' % top)
        print('binding', d[34], d.get(33, 0), vk, cnt)
