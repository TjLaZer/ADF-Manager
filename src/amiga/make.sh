#!/bin/sh
# Rebuilds ../unpack.inc from unpack.s (needs binutils for m68k-linux-gnu)
m68k-linux-gnu-as -m68000 --register-prefix-optional unpack.s -o /tmp/u.o && m68k-linux-gnu-objcopy -O binary -j .text /tmp/u.o /tmp/u.bin && python3 -c "
b=open('/tmp/u.bin','rb').read()
open('../unpack.inc','w').write('// Assembled from amiga/unpack.s\nstatic const unsigned char loader[] = {\n'+'\n'.join('    '+','.join('0x%02x'%x for x in b[i:i+20])+',' for i in range(0,len(b),20))+'\n};\n')"
