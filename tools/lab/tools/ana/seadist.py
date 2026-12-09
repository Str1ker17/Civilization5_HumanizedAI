import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.path.join(ROOT, 'runs')
W = int(os.environ.get('MAPW', '56'))
def hexd(x1, y1, x2, y2):
    best = 1 << 30
    for s in (-W, 0, W):
        q1, q2 = x1 - (y1 >> 1), x2 + s - (y2 >> 1)
        dq, dr = q2 - q1, y2 - y1
        best = min(best, max(abs(dq), abs(dr), abs(dq + dr)))
    return best
hist = collections.Counter()
for pre in sys.argv[1:]:
    for d in sorted(os.listdir(RUNS)):
        if not re.match(r'h8-(%s)-[a-z]+-[a-z]+-s\d+$' % pre, d):
            continue
        path = os.path.join(RUNS, d)
        checks = []
        for line in open(os.path.join(path, 'HumanizedWarLog.csv'), encoding='utf-8', errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) > 4 and f[3] == 'campaign check' and f[4].startswith('no target'):
                a = f[4].split()
                if int(a[4]) > 0 and int(a[6]) > 0 and int(a[10]) == 0 and int(f[0]) >= 50:
                    checks.append((int(f[0]), int(f[1])))
        if not checks:
            continue
        want = set(t for t, p in checks)
        pos = collections.defaultdict(list)
        for kind, ints, blob in journal.parse(journal.load(os.path.join(path, 'journal.hj.gz'))):
            if kind == 10 and ints[2] == 1 and ints[0] in want:
                fl = dict(zip(journal.CITY_FIELDS, ints[4:]))
                pos[(ints[0], ints[1])].append((fl['x'], fl['y']))
        for t, p in checks:
            own = pos.get((t, p), [])
            enemy = [c for (tt, pp), cs in pos.items() if tt == t and pp != p and 1 <= pp <= 4 for c in cs]
            if not own or not enemy:
                hist['no data'] += 1
                continue
            m = min(hexd(a[0], a[1], b[0], b[1]) for a in own for b in enemy)
            hist['<=15' if m <= 15 else '16-20' if m <= 20 else '21-25' if m <= 25 else '>25'] += 1
print(dict(hist))
