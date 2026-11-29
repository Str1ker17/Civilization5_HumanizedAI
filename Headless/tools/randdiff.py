import sys


def load(path):
    out = []
    for line in open(path, encoding='utf-8', errors='replace'):
        line = line.strip()
        if not line or line.startswith('Game Turn'):
            continue
        p = [x.strip() for x in line.split(',')]
        out.append((p[0], p[1], p[2], p[3], p[4], ','.join(p[7:])))
    return out


a = load(sys.argv[1])
b = load(sys.argv[2])
d = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), None)
print('calls', len(a), len(b), 'first diff', d)
if d is not None:
    for j in range(max(0, d - 8), min(d + 6, len(a), len(b))):
        print('A', a[j])
        print('B', b[j])
