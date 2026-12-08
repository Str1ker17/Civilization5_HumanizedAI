import struct, sys


def load(path):
    d = open(path, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    optsz = struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    base, = struct.unpack_from('<I', d, opt + 28)
    size_img, = struct.unpack_from('<I', d, opt + 56)
    size_hdr, = struct.unpack_from('<I', d, opt + 60)
    dirs = opt + 96
    imp_rva, imp_sz = struct.unpack_from('<II', d, dirs + 8)
    secs = []
    for i in range(nsec):
        s = pe + 24 + optsz + 40 * i
        name = d[s:s + 8].rstrip(b'\0').decode('latin-1')
        vsz, va, rsz, roff = struct.unpack_from('<IIII', d, s + 8)
        secs.append((name, va, vsz, roff, rsz))
    img = bytearray(size_img)
    img[0:size_hdr] = d[0:size_hdr]
    for name, va, vsz, roff, rsz in secs:
        n = min(vsz, rsz) if vsz else rsz
        img[va:va + n] = d[roff:roff + n]
    return d, base, img, secs, imp_rva


def imports(img, base, imp_rva):
    out = {}
    p = imp_rva
    while True:
        oft, ts, fc, name_rva, ft = struct.unpack_from('<IIIII', img, p)
        if not name_rva:
            break
        dll = img[name_rva:img.index(b'\0', name_rva)].decode('latin-1')
        q = oft or ft
        slot = ft
        while True:
            v, = struct.unpack_from('<I', img, q)
            if not v:
                break
            if v & 0x80000000:
                nm = '#%d' % (v & 0xffff)
            else:
                nm = img[v + 2:img.index(b'\0', v + 2)].decode('latin-1')
            out[base + slot] = (dll, nm)
            q += 4
            slot += 4
        p += 20
    return out


if __name__ == '__main__':
    d, base, img, secs, imp_rva = load(sys.argv[1])
    imp = imports(img, base, imp_rva)
    if sys.argv[2] == 'slots':
        for a in sys.argv[3:]:
            print(a, imp.get(int(a, 16)))
    elif sys.argv[2] == 'image':
        open(sys.argv[3], 'wb').write(img)
        print('base %x size %x' % (base, len(img)))
        for s in secs:
            print(s[0], hex(base + s[1]), hex(s[2]))
