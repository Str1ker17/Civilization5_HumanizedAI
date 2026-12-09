import struct
import sys
import zlib


def find_body(d):
    i = d.find(b'\x78\x9c')
    while i >= 0:
        n = struct.unpack_from('<I', d, i - 4)[0]
        if 0 < n <= 0x10000:
            j = i - 4
            ok = True
            while j < len(d):
                n = struct.unpack_from('<I', d, j)[0]
                if n == 0 or n > 0x10000 or j + 4 + n > len(d):
                    ok = False
                    break
                j += 4 + n
            if ok and j == len(d):
                return i - 4
        i = d.find(b'\x78\x9c', i + 1)
    return -1


def body_of(path):
    d = open(path, 'rb').read()
    s = find_body(d)
    if s < 0:
        return d
    out = []
    j = s
    while j < len(d):
        n = struct.unpack_from('<I', d, j)[0]
        out.append(d[j + 4:j + 4 + n])
        j += 4 + n
    return zlib.decompressobj().decompress(b''.join(out))


def u32(b, p):
    return struct.unpack_from('<I', b, p)[0]


def try_vector(b, p):
    count = u32(b, p)
    if count == 0 or count > 2000:
        return None
    q = p + 4
    names = []
    for _ in range(count):
        n = u32(b, q)
        if n == 0 or n > 300:
            return None
        s = b[q + 4:q + 4 + n]
        if not all(32 <= c < 127 for c in s):
            return None
        names.append(s.decode())
        q += 4 + n
    vcount = u32(b, q)
    if vcount != count:
        return None
    q += 4
    sizes = []
    for _ in range(count):
        m = u32(b, q)
        if m > 100000:
            return None
        q += 4
        turns = []
        for _ in range(m):
            k, v = struct.unpack_from('<Ii', b, q)
            turns.append((k, v))
            q += 8
        sizes.append(turns)
    return names, sizes, q


def main():
    b = body_of(sys.argv[1])
    key = b'REPLAYDATASET_'
    seen = set()
    found = 0
    pos = b.find(key)
    while pos >= 0:
        for back in range(4, 4000, 1):
            start = pos - 4 - back
            if start < 0 or start in seen:
                continue
            r = try_vector(b, start)
            if r and pos < r[2]:
                names, sets, end = r
                seen.add(start)
                found += 1
                empty = [names[i] for i in range(len(names)) if not sets[i]]
                print('vector at %d datasets %d rows %d empty %d' % (start, len(names), sum(len(x) for x in sets), len(empty)))
                for i, nm in enumerate(names):
                    if len(names) < 40 or not sets[i]:
                        t = sets[i]
                        print('   %-45s n=%d%s' % (nm, len(t), (' turns %d..%d' % (t[0][0], t[-1][0])) if t else ' EMPTY'))
                pos = b.find(key, end)
                break
        else:
            pos = b.find(key, pos + 1)
            continue
    print('vectors', found)


main()
