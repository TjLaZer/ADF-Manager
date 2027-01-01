#!/bin/sh
# Rebuilds ../unpack.inc from unpack.s and unpack_imp.s (needs binutils for m68k-linux-gnu)
for f in unpack unpack_imp; do m68k-linux-gnu-as -m68000 --register-prefix-optional $f.s -o /tmp/$f.o && m68k-linux-gnu-objcopy -O binary -j .text /tmp/$f.o /tmp/$f.bin || exit 1; done
python3 -c "
f=lambda n,b:'static const unsigned char '+n+'[] = {\n'+'\n'.join('    '+','.join('0x%02x'%x for x in b[i:i+20])+',' for i in range(0,len(b),20))+'\n};\n'
open('../unpack.inc','w').write('// Assembled from amiga/unpack.s and amiga/unpack_imp.s\n'+f('loader',open('/tmp/unpack.bin','rb').read())+f('loaderImp',open('/tmp/unpack_imp.bin','rb').read()))"
