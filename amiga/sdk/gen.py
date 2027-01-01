# Makes ami.h (calls into the Amiga's libraries) from AROS's library lists. Usage: gen.py AROSDIR > ami.h
import re, sys
A = sys.argv[1] + '/'
libs = [('SysBase', 'struct ExecBase *', 'rom/exec/exec.conf', 1), ('DOSBase', 'struct DosLibrary *', 'rom/dos/dos.conf', 1), ('IntuitionBase', 'struct IntuitionBase *', 'rom/intuition/intuition.conf', 5), ('GfxBase', 'struct GfxBase *', 'rom/graphics/graphics.conf', 5),
        ('GadToolsBase', 'struct Library *', 'workbench/libs/gadtools/gadtools.conf', 5), ('AslBase', 'struct Library *', 'workbench/libs/asl/asl.conf', 5), ('IconBase', 'struct Library *', 'workbench/libs/icon/icon.conf', 5), ('WorkbenchBase', 'struct Library *', 'workbench/libs/workbench/workbench.conf', 5),
        ('CyberGfxBase', 'struct Library *', 'workbench/libs/cgfx/cybergraphics.conf', 5), ('UtilityBase', 'struct Library *', 'rom/utility/utility.conf', 5), ('LayersBase', 'struct Library *', 'rom/hyperlayers/layers.conf', 5), ('DataTypesBase', 'struct Library *', 'workbench/libs/datatypes/datatypes.conf', 5), ('KeymapBase', 'struct Library *', 'rom/keymap/keymap.conf', 5)]
want = set(open(sys.path[0] + '/calls.txt').read().split())
out = []; seen = {}
small = re.compile(r'^(const\s+)?(WORD|UWORD|BYTE|UBYTE|BOOL|LONG|ULONG|IPTR|Tag|ClassID_|SIPTR|int|unsigned)$')
for base, bt, f, off in libs:
    t = open(A + f, encoding='latin1').read(); t = t.split('##begin functionlist')[1].split('##end functionlist')[0]
    if out is not None: out.append('extern %s%s;' % (bt, base))
    started = 0; t = t.rstrip()
    for l in t.split('\n'):
        if l.startswith('#'): continue
        if not l.strip(): off += started; continue       # an empty line is an empty place in the list
        started = 1; l = l.split('#')[0].strip()
        if l.startswith('.'):
            p = l.split()
            if p[0] == '.skip': off += int(p[1])
            continue
        m = re.match(r'^(.*?)(\w+)\s*\((.*)\)\s*\(([^()]*)\)$', l)
        if not m: sys.exit('? ' + l)
        ret, name, args, regs = m.group(1).strip(), m.group(2), m.group(3).strip(), [r.strip().lower() for r in m.group(4).split(',') if r.strip()]
        n = -6 * off; off += 1; seen[name] = n
        if name not in want: continue
        ps = []; d = 0; cur = ''
        for c in args:
            if c == '(': d += 1
            if c == ')': d -= 1
            if c == ',' and not d: ps.append(cur); cur = ''
            else: cur += c
        if cur.strip(): ps.append(cur)
        assert len(ps) == len(regs), l
        sig = []; decl = []; use = []; a5 = False
        for i, (p, r) in enumerate(zip(ps, regs)):
            pm = re.match(r'^(.*?)(\w+)$', p.strip()); ty = pm.group(1).strip()
            if '(' in p: ty = 'void *'
            if small.match(ty): ty = 'long'
            else: ty = 'const void *'
            sig.append('%s p%d' % (ty, i)); decl.append('register %s r%d asm("%s") = p%d;' % (ty, i, r, i)); use.append(('"+r"(r%d)' if r in ('d0', 'd1', 'a0', 'a1') else '"r"(r%d)') % i)
        v = ret.upper() in ('VOID',); rn = [i for i, r in enumerate(regs) if r == 'd0']
        io = [u for u in use if u.startswith('"+')]; ins = [u for u in use if not u.startswith('"+')]; cl = ['"%s"' % r for r in ('d0', 'd1', 'a0', 'a1') if r not in regs]
        if not rn: decl.append('register long res asm("d0");'); io.insert(0, '"=r"(res)'); cl.remove('"d0"'); res = 'res'
        else: res = 'r%d' % rn[0]
        cast = '' if v else ' return (%s)%s;' % (ret, res if ret.strip().endswith('*') or ret not in ('BOOL', 'WORD', 'UWORD', 'BYTE', 'UBYTE') else '(long)' + res)
        out.append('static inline %s %s(%s) { %s asm volatile("move.l %%%%a6,-(%%%%sp)\\n\\tmove.l %s,%%%%a6\\n\\tjsr %d(%%%%a6)\\n\\tmove.l (%%%%sp)+,%%%%a6" : %s : %s : %s);%s }' % ('void' if v else ret, name, ', '.join(sig) or 'void', ' '.join(decl), base, n, ', '.join(io), ', '.join(ins), ', '.join(cl + ['"cc"', '"memory"']), cast))
miss = want - set(seen)
if miss: sys.exit('Not found: ' + ' '.join(miss))
check = dict(Open=-30, OpenWindowTagList=-606, GetMsg=-372, AllocMem=-198, AllocVec=-684, Text=-60, CreateGadgetA=-30, AslRequest=-60, ObtainBestPenA=-840, GetDiskObject=-78, NewObjectA=-636, WritePixelArray=-126, AddAppWindowA=-48, EasyRequestArgs=-588, SystemTagList=-606, OpenLibrary=-552, DoIO=-456, GetRGB32=-900, WritePixelLine8=-774, FindTagItem=-30, MatchFirst=-822, SetWindowPointerA=-816, WBInfo=-90, OpenWorkbenchObjectA=-96, CreateMsgPort=-666, StackSwap=-732, CacheClearU=-636, LockPubScreen=-510, FreeDiskObject=-90, WorkbenchControlA=-108, SetFileDate=-396, NameFromLock=-402, AddPart=-882, WhichLayer=-132, GT_GetIMsg=-72, CreateContext=-114, GetVisualInfoA=-126)
for k, v in check.items():
    if seen.get(k) != v: sys.exit('Wrong place for %s: %s' % (k, seen.get(k)))
print('// Calls into the Amiga\'s libraries. Made by gen.py from the AROS library lists.\n#pragma once'); print('\n'.join(out))
