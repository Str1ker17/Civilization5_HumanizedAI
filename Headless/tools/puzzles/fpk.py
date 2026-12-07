import os, struct, sys


def entries(path):
    with open(path, 'rb') as f:
        data = f.read()
    version, magic = struct.unpack_from('<I4s', data, 0)
    if magic != b'FPK_':
        raise SystemExit('not an FPK: %s' % path)
    count = struct.unpack_from('<I', data, 10)[0]
    pos = 14
    out = []
    for _ in range(count):
        n = struct.unpack_from('<I', data, pos)[0]
        name = data[pos + 4:pos + 4 + n].decode('latin-1')
        pos += 4 + n
        pos += (4 - n % 4) % 4
        size, offset = struct.unpack_from('<II', data, pos + 8)
        pos += 16
        out.append((name, size, offset))
    return data, out


if __name__ == '__main__':
    cmd, path = sys.argv[1], sys.argv[2]
    data, items = entries(path)
    if cmd == 'list':
        for name, size, offset in items:
            print('%10d %s' % (size, name))
    elif cmd == 'extract':
        want = set(a.lower() for a in sys.argv[4:])
        outdir = sys.argv[3]
        os.makedirs(outdir, exist_ok=True)
        for name, size, offset in items:
            if not want or name.lower() in want:
                with open(os.path.join(outdir, os.path.basename(name)), 'wb') as f:
                    f.write(data[offset:offset + size])
                print('extracted', name, size)
