import struct, sys, subprocess, bisect

def streams(path):
    data = open(path, 'rb').read()
    magic = b'Microsoft C/C++ MSF 7.00\r\n\x1aDS\x00\x00\x00'
    assert data[:len(magic)] == magic
    bs, fpm, nblocks, dirsize, _, mapaddr = struct.unpack_from('<6I', data, 32)
    ndir = (dirsize + bs - 1) // bs
    dirblocks = struct.unpack_from('<%dI' % ndir, data, mapaddr * bs)
    d = b''.join(data[b * bs:(b + 1) * bs] for b in dirblocks)[:dirsize]
    n = struct.unpack_from('<I', d, 0)[0]
    sizes = struct.unpack_from('<%dI' % n, d, 4)
    pos = 4 + 4 * n
    out = []
    for s in sizes:
        if s == 0xFFFFFFFF:
            out.append(b'')
            continue
        k = (s + bs - 1) // bs
        blocks = struct.unpack_from('<%dI' % k, d, pos)
        pos += 4 * k
        out.append(b''.join(data[b * bs:(b + 1) * bs] for b in blocks)[:s])
    return out

def publics(pdb):
    st = streams(pdb)
    dbi = st[3]
    symrec = struct.unpack_from('<H', dbi, 20)[0]
    recs = st[symrec]
    pos = 0
    out = []
    while pos + 4 <= len(recs):
        ln, kind = struct.unpack_from('<HH', recs, pos)
        if kind == 0x110E:
            flags, off, seg = struct.unpack_from('<IIH', recs, pos + 4)
            name = recs[pos + 14:recs.index(b'\0', pos + 14)].decode('latin1')
            out.append((seg, off, name))
        pos += ln + 2
    return out

def sections(dll):
    txt = subprocess.run(['objdump', '-h', dll], capture_output=True, text=True).stdout
    secs = []
    for l in txt.splitlines():
        p = l.split()
        if len(p) >= 4 and p[0].isdigit():
            secs.append(int(p[3], 16))
    return secs

dll, pdb = sys.argv[1], sys.argv[2]
secs = sections(dll)
syms = sorted((secs[seg - 1] + off, name) for seg, off, name in publics(pdb) if 0 < seg <= len(secs))
addrs = [a for a, n in syms]
for a in sys.argv[3:]:
    x = int(a, 16)
    i = bisect.bisect_right(addrs, x) - 1
    print(a, syms[i][1] if i >= 0 else '?', '+0x%x' % (x - syms[i][0]) if i >= 0 else '')
