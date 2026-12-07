import struct, sys, bisect, collections, re
pdb, dll, base = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
d = open(pdb, 'rb').read()
bs, fpm, nblocks, dirsize, _, dirmap = struct.unpack_from('<IIIIII', d, 32)
def block(i):
    return d[i * bs:(i + 1) * bs]
nd = (dirsize + bs - 1) // bs
dirdata = b''.join(block(i) for i in struct.unpack_from('<%dI' % nd, block(dirmap)))[:dirsize]
ns = struct.unpack_from('<I', dirdata, 0)[0]
sizes = struct.unpack_from('<%dI' % ns, dirdata, 4)
pos = 4 + 4 * ns
streams = []
for s in sizes:
    s = 0 if s == 0xFFFFFFFF else s
    n = (s + bs - 1) // bs
    bl = struct.unpack_from('<%dI' % n, dirdata, pos)
    pos += 4 * n
    streams.append(b''.join(block(i) for i in bl)[:s])
recs = streams[struct.unpack_from('<H', streams[3], 20)[0]]
pe = open(dll, 'rb').read()
po = struct.unpack_from('<I', pe, 0x3C)[0]
nsec = struct.unpack_from('<H', pe, po + 6)[0]
opt = struct.unpack_from('<H', pe, po + 20)[0]
secs = [struct.unpack_from('<I', pe, po + 24 + opt + 40 * i + 12)[0] for i in range(nsec)]
syms = []
p = 0
while p + 4 <= len(recs):
    ln, typ = struct.unpack_from('<HH', recs, p)
    if typ == 0x110E:
        fl, off, seg = struct.unpack_from('<IIH', recs, p + 4)
        name = recs[p + 14:recs.index(b'\0', p + 14)].decode('latin-1')
        if 1 <= seg <= len(secs):
            syms.append((secs[seg - 1] + off, name))
    p += ln + 2
syms.sort()
keys = [s[0] for s in syms]
cnt = collections.Counter()
dsos = collections.Counter()
total = 0
for line in sys.stdin:
    m = re.match(r'\s*([0-9a-f]+)\s+(?:\S+\s+)?\((.*)\)\s*$', line)
    if not m:
        continue
    ip, dso = int(m.group(1), 16), m.group(2)
    total += 1
    dsos[dso.split('/')[-1]] += 1
    if base <= ip < base + 0x2000000:
        i = bisect.bisect_right(keys, ip - base) - 1
        cnt[syms[i][1] if i >= 0 else '?'] += 1
print('samples', total)
for k, v in dsos.most_common(10):
    print('%6.2f%% %s' % (100.0 * v / total, k))
print('--- inside the DLL by function')
for k, v in cnt.most_common(40):
    print('%6.2f%% %s' % (100.0 * v / total, k))
