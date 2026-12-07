import struct, sys, bisect
f = open(sys.argv[1], 'rb').read()
po = struct.unpack_from('<I', f, 0x3C)[0]
nsec = struct.unpack_from('<H', f, po + 6)[0]
optsz = struct.unpack_from('<H', f, po + 20)[0]
opt = po + 24
exp_rva = struct.unpack_from('<I', f, opt + 96)[0]
secs = []
for i in range(nsec):
    o = opt + optsz + 40 * i
    vs, va, rs, ra = struct.unpack_from('<IIII', f, o + 8)
    secs.append((va, max(vs, rs), ra))
def off(rva):
    for va, sz, ra in secs:
        if va <= rva < va + sz: return rva - va + ra
    return None
e = off(exp_rva)
nfun, nnames, afun, anames, aord = struct.unpack_from('<IIIII', f, e + 20)
funs = struct.unpack_from('<%dI' % nfun, f, off(afun))
names = struct.unpack_from('<%dI' % nnames, f, off(anames))
ords = struct.unpack_from('<%dH' % nnames, f, off(aord))
syms = sorted((funs[o], f[off(n):f.index(b'\0', off(n))].decode()) for n, o in zip(names, ords))
keys = [s[0] for s in syms]
for a in sys.argv[2:]:
    x = int(a, 16)
    i = bisect.bisect_right(keys, x) - 1
    print(a, syms[i][1] if i >= 0 else '?', hex(x - syms[i][0]) if i >= 0 else '')
