# Turns a program linked twice, the second time with its sections 1, 2 and 3 MB higher, into an AmigaDOS program: whatever differs is an address. Usage: hunk.py first.elf second.elf out
import struct, sys
STEP = 0x100000; W = ['.text', '.data', '.bss']
def load(f):
    d = open(f, 'rb').read(); so = struct.unpack('>I', d[32:36])[0]; n = struct.unpack('>H', d[48:50])[0]; sec = [struct.unpack('>10I', d[so + i * 40:so + i * 40 + 40]) for i in range(n)]; names = sec[struct.unpack('>H', d[50:52])[0]][4]; r = {}; odd = None
    for s in sec:
        w = d[names + s[0]:d.index(b'\0', names + s[0])].decode()
        if w in W: r[w] = (s[3], s[5], bytearray(d[s[4]:s[4] + s[5]]) if s[1] != 8 else None)
        if s[1] == 2:
            t = sec[s[6]][4]
            for o in range(s[4], s[4] + s[5], 16):
                v = struct.unpack('>IIIBBH', d[o:o + 16])
                if d[t + v[0]:t + v[0] + 7] == b'oddRel\0': odd = v[1]
    return [r[w] for w in W], odd
a, odd = load(sys.argv[1]); b, _ = load(sys.argv[2]); rel = [[[] for _ in W] for _ in W]; odds = []
for k in range(2):
    x, y = a[k][2], b[k][2]; assert len(x) == len(y); i = 0
    while i < len(x):
        if x[i] == y[i]: i += 1; continue
        off = i - 1; v, w = struct.unpack('>I', x[off:off + 4])[0], struct.unpack('>I', y[off:off + 4])[0]; t = (w - v) // STEP - 1
        if (w - v) % STEP or not 0 <= t < 3: sys.exit('Not an address at %d:%x (%x %x)' % (k, off, v, w))
        v -= a[t][0]
        if not 0 <= v <= a[t][1] + 4: sys.exit('Points outside the program at %d:%x' % (k, off))
        if off & 1: odds.append((k, off, t, v)); x[off:off + 4] = bytes(4)
        else: rel[k][t].append(off); x[off:off + 4] = struct.pack('>I', v)
        i = off + 4
# A 68000 cannot change an address at an odd place, and AmigaDOS does not take care of that, so the startup code gets a list of them
q = a[1][2]; q += bytes(-len(q) % 4); o = odd - a[1][0]; q[o:o + 8] = struct.pack('>II', len(q), len(odds)); rel[1][1].append(o)
for k, off, t, v in odds: rel[1][k].append(len(q)); rel[1][t].append(len(q) + 4); q += struct.pack('>II', off, v)
L = lambda *v: struct.pack('>%dI' % len(v), *v); size = [(len(a[0][2]) + 3) // 4, len(q) // 4, (a[2][1] + 3) // 4]; o = L(0x3f3, 0, 3, 0, 2, *size)
for k in range(2):
    p = bytes(a[k][2]); p += bytes(-len(p) % 4); o += L(0x3ea if k else 0x3e9, size[k]) + p + L(0x3ec)
    for t, r in enumerate(rel[k]):
        for j in range(0, len(r), 65535): c = r[j:j + 65535]; o += L(len(c), t, *c)
    o += L(0, 0x3f2)
o += L(0x3eb, size[2], 0x3f2); open(sys.argv[3], 'wb').write(o); print('%s: %d bytes, %s in memory, %d odd' % (sys.argv[3], len(o), ' + '.join(str(s * 4) for s in size), len(odds)))
