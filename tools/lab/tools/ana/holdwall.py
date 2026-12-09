import re, glob, sys, collections, os
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
R = os.path.join(ROOT, 'runs')
RANGED = re.compile(r'ARCHER|BOWMAN|CROSSBOW|CATAPULT|TREBUCHET|CANNON|ARTILLERY|HWACHA|BALLISTA|GATLING')
def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y
def dist(a, b):
    a1, b1 = cube(*a), cube(*b)
    return max(abs(a1[i] - b1[i]) for i in range(3))
def game(d):
    import os
    if not os.path.exists(d + '/HumanizedWarLog.csv'):
        return 0, 0, 0
    target, assault = None, {}
    for l in open(d + '/HumanizedWarLog.csv', encoding='utf-8', errors='replace'):
        p = l.split(', ', 4)
        if len(p) < 5 or p[1] != '1' or p[2] != 'war':
            continue
        t, kind, rest = int(p[0]), p[3], p[4]
        if kind == 'campaign launched':
            m = re.search(r' at (\d+):(\d+) rally', rest); target = (int(m.group(1)), int(m.group(2))) if m else None
        elif kind == 'campaign retarget':
            m = re.search(r' at (\d+):(\d+) blocks', rest); target = (int(m.group(1)), int(m.group(2))) if m else target
        elif kind in ('campaign assault', 'campaign siege') and target:
            assault[t] = target
    wall = collections.Counter()
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[1] != 'end' or x[2] != '1':
            continue
        t = int(x[0])
        if t in assault and RANGED.search(x[4]) and dist((int(x[6]), int(x[7])), assault[t]) == 1:
            wall[t] += 1
    return len(assault), sum(wall.values()), sum(1 for t in assault if wall[t])
for pre in sys.argv[1:]:
    ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
    with Pool(12) as p:
        rs = p.map(game, ds)
    n = len(rs)
    print('%-8s assault turns %.2f  ranged-at-wall unit-turns %.2f  turns with any %.2f  per assault turn %.3f' % (pre, sum(r[0] for r in rs) / n, sum(r[1] for r in rs) / n, sum(r[2] for r in rs) / n, sum(r[1] for r in rs) / max(1, sum(r[0] for r in rs))))
