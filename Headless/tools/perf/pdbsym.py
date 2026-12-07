import struct, sys, bisect
pdb, dll, rvas = sys.argv[1], sys.argv[2], [int(x, 16) for x in sys.argv[3:]]
d = open(pdb, 'rb').read()
bs, fpm, nblocks, dirsize, _, dirmap = struct.unpack_from('<IIIIII', d, 32)
def block(i):
    return d[i * bs:(i + 1) * bs]
ndirblocks = (dirsize + bs - 1) // bs
dirblocks = struct.unpack_from('<%dI' % ndirblocks, block(dirmap))
dirdata = b''.join(block(i) for i in dirblocks)[:dirsize]
nstreams = struct.unpack_from('<I', dirdata, 0)[0]
sizes = struct.unpack_from('<%dI' % nstreams, dirdata, 4)
pos = 4 + 4 * nstreams
streams = []
for s in sizes:
    if s == 0xFFFFFFFF:
        s = 0
    n = (s + bs - 1) // bs
    bl = struct.unpack_from('<%dI' % n, dirdata, pos)
    pos += 4 * n
    streams.append(b''.join(block(i) for i in bl)[:s])
dbi = streams[3]
symrec = struct.unpack_from('<H', dbi, 20)[0]
recs = streams[symrec]
pe = open(dll, 'rb').read()
peoff = struct.unpack_from('<I', pe, 0x3C)[0]
nsec = struct.unpack_from('<H', pe, peoff + 6)[0]
optsize = struct.unpack_from('<H', pe, peoff + 20)[0]
secs = []
for i in range(nsec):
    o = peoff + 24 + optsize + 40 * i
    secs.append(struct.unpack_from('<I', pe, o + 12)[0])
syms = []
p = 0
while p + 4 <= len(recs):
    ln, typ = struct.unpack_from('<HH', recs, p)
    if typ == 0x110E:
        flags, off, seg = struct.unpack_from('<IIH', recs, p + 4)
        name = recs[p + 14:recs.index(b'\0', p + 14)].decode('latin-1')
        if 1 <= seg <= len(secs):
            syms.append((secs[seg - 1] + off, name))
    p += ln + 2
syms.sort()
keys = [s[0] for s in syms]
for r in rvas:
    i = bisect.bisect_right(keys, r) - 1
    print(hex(r), syms[i][1] if i >= 0 else '?', '+' + hex(r - syms[i][0]) if i >= 0 else '')
