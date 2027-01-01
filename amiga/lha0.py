# Rewrites an archive with plain (level 0) headers, which every LhA for the Amiga reads. lha0.py IN OUT
import sys, time
b = open(sys.argv[1], 'rb').read(); o = bytearray(); a = 0
while a + 24 < len(b):
    n = b[a] | b[a + 1] << 8; h = b[a:a + n]; assert h[20] == 2; m = h[2:7]; size = int.from_bytes(h[7:11], 'little'); full = int.from_bytes(h[11:15], 'little'); t = time.gmtime(int.from_bytes(h[15:19], 'little')); crc = h[21:23]; p = 24; name = path = b''
    while True:
        l = h[p] | h[p + 1] << 8
        if not l: break
        k, v = h[p + 2], h[p + 3:p + l]
        if k == 1: name = v
        if k == 2: path = v.replace(b'\xff', b'\\')
        p += l
    data = b[a + n:a + n + size]; a += n + size
    if m == b'-lhd-': continue
    full_name = path + name; dos = (t.tm_year - 1980) << 25 | t.tm_mon << 21 | t.tm_mday << 16 | t.tm_hour << 11 | t.tm_min << 5 | t.tm_sec // 2
    r = m + size.to_bytes(4, 'little') + full.to_bytes(4, 'little') + dos.to_bytes(4, 'little') + b'\0\0' + bytes([len(full_name)]) + full_name + crc; o += bytes([len(r), sum(r) & 255]) + r + data
open(sys.argv[2], 'wb').write(o + b'\0')
