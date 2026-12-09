import glob, math, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
END = re.compile(r'^(\d+), end, 1, \d+, \S+, (\d+), (\d+), (\d+), .*combat=1 ')
MINORS = range(22, 63)
OWNER = journal.MAP_FIELDS.index('owner')
EXPLORE = (10, 21)


def one(run):
    width = 0
    changes = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 3:
            width = ints[4]
            n = 1 + len(journal.MAP_FIELDS)
            for i in range(5, len(ints), n):
                changes.setdefault(ints[0], []).append((ints[i], ints[i + 1 + OWNER]))
    owner = {}
    by_turn = {}
    for t in sorted(changes):
        for plot, o in changes[t]:
            owner[plot] = o
        by_turn[t] = dict(owner)
    turns = sorted(by_turn)
    o = {'land': 0, 'explore': 0, 'land_T100': 0}
    cur, k = {}, 0
    for l in open(run + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        m = END.match(l)
        if not m or not width:
            continue
        t = int(m.group(1))
        while k < len(turns) and turns[k] <= t:
            cur = by_turn[turns[k]]
            k += 1
        plot = int(m.group(4)) * width + int(m.group(3))
        if cur.get(plot, -1) in MINORS:
            key = 'explore' if int(m.group(2)) in EXPLORE else 'land'
            o[key] += 1
            if key == 'land' and t <= 100:
                o['land_T100'] += 1
    return o


if __name__ == '__main__':
    base, arm = sys.argv[1], sys.argv[2]
    games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(R + '/h8-' + arm + '-*'))
    games = [g for g in games if os.path.exists(R + '/h8-%s-%s/journal.hj.gz' % (base, g))]
    with Pool(12) as p:
        rb = p.map(one, [R + '/h8-%s-%s' % (base, g) for g in games])
        ra = p.map(one, [R + '/h8-%s-%s' % (arm, g) for g in games])
    print('%s vs %s, %d pairs: our combat unit-turns ending on city-state land (friendship not checked)' % (base, arm, len(games)))
    for key in sorted(rb[0]) if rb else []:
        d = [a[key] - b[key] for b, a in zip(rb, ra)]
        m = sum(d) / len(d)
        se = math.sqrt(sum((x - m) ** 2 for x in d) / max(1, len(d) - 1) / len(d))
        mb = sum(b[key] for b in rb) / len(d)
        print('  %-10s %8.2f %8.2f %+7.2f +- %.2f' % (key, mb, mb + m, m, se))
