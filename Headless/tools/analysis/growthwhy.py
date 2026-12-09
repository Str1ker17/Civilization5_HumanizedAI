import collections, glob, math, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
GOODY = 2
HUN = 1
PROD = re.compile(r'^(\d+), 1, production, UNIT_SETTLER, ')
TARGET = re.compile(r'^(\d+), 1, settler target, UNIT_SETTLER, (\d+) at (\d+):(\d+) target (\d+):(\d+) ')
FOUND = re.compile(r'^(\d+), 1, found, [^,]*, (\d+):(\d+)[^,]*, (-?\d+)$')
MINORS = re.compile(r'^(\d+), 1, status, minors, met (\d+) ')
UNIT = re.compile(r'^(\d+), end, 1, (\d+), \S+, (\d+), (\d+), (\d+), ')


def dist(width, a, b):
    ax, ay, bx, by = a % width, a // width, b % width, b // width
    return journal_dist(ax, ay, bx, by)


def journal_dist(x1, y1, x2, y2):
    def cube(x, y):
        q = x - (y - (y & 1)) // 2
        return q, y, -q - y
    a, b = cube(x1, y1), cube(x2, y2)
    return max(abs(a[0] - b[0]), abs(a[1] - b[1]), abs(a[2] - b[2]))


def one(run):
    o = {}
    width = 0
    goody = {}
    popped = []
    units = collections.defaultdict(dict)
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 3:
            width = ints[4]
            n = 1 + len(journal.MAP_FIELDS)
            for i in range(5, len(ints), n):
                g = ints[i:i + n]
                imp = g[1 + journal.MAP_FIELDS.index('improvement')]
                if imp == GOODY:
                    goody[g[0]] = ints[0]
                elif g[0] in goody:
                    popped.append((ints[0], g[0]))
                    del goody[g[0]]
        if kind == 10 and ints[2] == 4:
            units[ints[0]][ints[1]] = [ints[i + 2] for i in range(4, len(ints), 4)]
    hun = 0
    for t, plot in popped:
        best = None
        for p, plots in units.get(t, {}).items():
            d = min((dist(width, plot, q) for q in plots if q >= 0), default=99)
            if best is None or d < best[0]:
                best = (d, p)
        if best and best[1] == HUN and best[0] <= 2:
            hun += 1
            for lim in (20, 40, 80):
                if t <= lim:
                    o['huts_T%d' % lim] = o.get('huts_T%d' % lim, 0) + 1
    for lim in (20, 40, 80):
        o.setdefault('huts_T%d' % lim, 0)
    econ = run + '/HumanizedEconomyLog.csv'
    prods, founds, first_target = [], [], {}
    met = {}
    for l in open(econ, encoding='utf-8', errors='replace'):
        m = PROD.match(l)
        if m:
            prods.append(int(m.group(1)))
            continue
        m = TARGET.match(l)
        if m:
            first_target.setdefault(m.group(2), (int(m.group(1)), int(m.group(3)), int(m.group(4)), int(m.group(5)), int(m.group(6))))
            continue
        m = FOUND.match(l.rstrip('\n'))
        if m:
            founds.append((int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(4))))
            continue
        m = MINORS.match(l)
        if m:
            met[int(m.group(1))] = int(m.group(2))
    for lim in (30, 50):
        vals = [v for t, v in met.items() if t <= lim]
        o['cs_met_T%d' % lim] = vals[-1] if vals else 0
    founds = founds[1:] if founds and founds[0][0] <= 1 else founds
    for k in range(3):
        o['settler%d_ordered' % (k + 2)] = prods[k] if k < len(prods) else 250
        o['city%d_founded' % (k + 2)] = founds[k][0] if k < len(founds) else 250
        o['city%d_score' % (k + 2)] = founds[k][3] if k < len(founds) else 0
    walks = sorted(first_target.values())
    for k in range(3):
        if k < len(walks) and k < len(founds):
            o['settler%d_walk' % (k + 2)] = founds[k][0] - walks[k][0]
            o['settler%d_dist' % (k + 2)] = journal_dist(walks[k][1], walks[k][2], founds[k][1], founds[k][2])
    pos = collections.defaultdict(dict)
    for l in open(run + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        m = UNIT.match(l)
        if m and m.group(3) == '10':
            pos[int(m.group(1))][m.group(2)] = (int(m.group(4)), int(m.group(5)))
    start = next(iter(pos.get(min(pos), {}).values()), None) if pos else None
    for lim in (10, 20, 30, 40):
        ds = [journal_dist(x, y, start[0], start[1]) for (x, y) in pos.get(lim, {}).values()] if start else []
        o['explorer_far_T%d' % lim] = max(ds) if ds else 0
    return o


def paired(rb, ra, key):
    d = [a[key] - b[key] for b, a in zip(rb, ra) if key in a and key in b]
    if len(d) < 2:
        return None
    m = sum(d) / len(d)
    se = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1) / len(d))
    mb = sum(b[key] for b, a in zip(rb, ra) if key in a and key in b) / len(d)
    return mb, m, se, len(d)


if __name__ == '__main__':
    base, arm = sys.argv[1], sys.argv[2]
    games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(R + '/h8-' + arm + '-*'))
    games = [g for g in games if os.path.exists(R + '/h8-%s-%s/journal.hj.gz' % (base, g)) and os.path.exists(R + '/h8-%s-%s/journal.hj.gz' % (arm, g))]
    with Pool(12) as p:
        rb = p.map(one, [R + '/h8-%s-%s' % (base, g) for g in games])
        ra = p.map(one, [R + '/h8-%s-%s' % (arm, g) for g in games])
    print('%s vs %s, %d pairs, Huns' % (base, arm, len(games)))
    for key in sorted(set(k for r in rb + ra for k in r)):
        v = paired(rb, ra, key)
        if v:
            print('  %-22s %8.2f %8.2f %+7.2f +- %.2f  (%d)' % (key, v[0], v[0] + v[1], v[1], v[2], v[3]))
