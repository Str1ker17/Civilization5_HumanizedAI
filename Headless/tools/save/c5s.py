import struct, sys, zlib

def find_body(d):
    i = d.find(b'\x78\x9c')
    while i >= 0:
        L = struct.unpack_from('<I', d, i - 4)[0]
        if 0 < L <= 0x10000:
            j = i - 4
            ok = True
            while j < len(d):
                L = struct.unpack_from('<I', d, j)[0]
                if L == 0 or L > 0x10000 or j + 4 + L > len(d):
                    ok = False
                    break
                j += 4 + L
            if ok and j == len(d):
                return i - 4
        i = d.find(b'\x78\x9c', i + 1)
    return -1

def dechunk(d, start):
    out = []
    j = start
    while j < len(d):
        L = struct.unpack_from('<I', d, j)[0]
        out.append(d[j + 4:j + 4 + L])
        j += 4 + L
    return b''.join(out)

def split(path):
    d = open(path, 'rb').read()
    s = find_body(d)
    comp = dechunk(d, s)
    o = zlib.decompressobj()
    body = o.decompress(comp)
    return d[:s], comp, body, o

if __name__ == '__main__':
    head, comp, body, o = split(sys.argv[1])
    print('head', len(head), 'comp', len(comp), 'body', len(body), 'eof', o.eof, 'unused', len(o.unused_data))
    if len(sys.argv) > 2:
        open(sys.argv[2] + '.head', 'wb').write(head)
        open(sys.argv[2] + '.body', 'wb').write(body)
