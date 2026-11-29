import sys, os, re

strip_ts = re.compile(r'^\[\d+\.\d+\] ')
header = re.compile(r'^(Civ Name,|\d+, Conquest, Spaceship, United Nations,)')

def turn(l):
    m = re.match(r'^(\d{3}),', l)
    if m:
        return int(m.group(1))
    p = l.split(',')
    if len(p) > 2 and p[2].strip().isdigit():
        return int(p[2])
    if len(p) > 1 and p[1].strip().isdigit():
        return int(p[1])
    return -1

def lines(path, maxturn):
    out = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for x in f:
            x = strip_ts.sub('', x.rstrip('\r\n'))
            if x and not header.match(x) and turn(x) <= maxturn:
                out.append(x)
    return out

A, B = sys.argv[1], sys.argv[2]
maxturn = int(sys.argv[3]) if len(sys.argv) > 3 else 9999
names = sorted(set(f for f in os.listdir(A) if f.endswith('.csv')) & set(f for f in os.listdir(B) if f.endswith('.csv')))
first = None
same = 0
for f in names:
    a = lines(os.path.join(A, f), maxturn)
    b = lines(os.path.join(B, f), maxturn)
    if a == b:
        same += 1
        continue
    d = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), None)
    if d is None:
        print('%-34s prefix same, %d vs %d lines' % (f, len(a), len(b)))
        continue
    t = max(turn(a[d]), turn(b[d]))
    print('%-34s diff at line %d turn %d' % (f, d, t))
    print('    A: %s' % a[d][:140])
    print('    B: %s' % b[d][:140])
    if first is None or t < first[0]:
        first = (t, f)
print('same %d of %d files; earliest diff %s' % (same, len(names), first))
