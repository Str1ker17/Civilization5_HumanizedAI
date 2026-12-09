import collections, glob, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
from multiprocessing import Pool
import lossreal, lossmap


def dist(a, b):
    def cube(x, y):
        q = x - (y - (y & 1)) // 2
        return q, y, -q - y
    A, B = cube(*a), cube(*b)
    return max(abs(A[i] - B[i]) for i in range(3))


def one(d):
    dead = lossreal.deaths(d)
    rows = []
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) >= 9 and x[2] == '1' and 'combat=1' in l:
            rows.append((int(x[0]), x[1], x[3], x[4], (int(x[6]), int(x[7]))))
    first, last, lastrow = {}, {}, {}
    for t, k, uid, typ, p in rows:
        first.setdefault(uid, (t, typ, p))
        lastrow[uid] = (t, k, typ, p)
        if k == 'end':
            last[uid] = (t, typ, p)
    lm = lossmap.game(d) or []
    res = collections.Counter()
    used = set()
    for cat, typ, t, hp in lm:
        u = next((u for u, (tt, ty, p) in last.items() if tt == t and ty == 'UNIT_' + typ and u not in used), None)
        if u is None:
            continue
        used.add(u)
        if u in dead:
            continue
        lt, lk, ltyp, lp = lastrow[u]
        new = [(nu, ft, ftyp, fp) for nu, (ft, ftyp, fp) in first.items() if nu != u and ft in (lt, lt + 1) and ftyp != typ and dist(fp, lp) <= 3]
        res[(cat, 'new unit near (upgrade?)' if new else 'nothing near', 'last row ' + lk)] += 1
    return res


if __name__ == '__main__':
    ds = sorted(glob.glob(os.path.join(ROOT, 'runs', 'h8-%s-*') % sys.argv[1]))
    tot = collections.Counter()
    with Pool(12) as p:
        for r in p.map(one, ds):
            tot.update(r)
    for k, v in sorted(tot.items(), key=lambda kv: -kv[1])[:16]:
        print('%-26s %-26s %-14s %.2f' % (k[0], k[1], k[2], v / len(ds)))
