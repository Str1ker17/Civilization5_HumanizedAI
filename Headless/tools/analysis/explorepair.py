import collections, glob, math, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, ROOT + '/Headless/tools/journal')
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
U = re.compile(r'^(\d+), (start|end), 1, (\d+), (\S+), (\d+), ')


def one(run):
    o = collections.Counter()
    explorers = {}
    for l in open(run + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        m = U.match(l)
        if not m:
            continue
        ai = int(m.group(5))
        if ai in (10, 21):
            explorers.setdefault(m.group(3), (m.group(4), ai, int(m.group(1))))
    for uid, (typ, ai, t) in explorers.items():
        o['expl_' + ('sea' if ai == 21 else 'land')] += 1
        o['type_' + typ] += 1
    cities = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 0 and ints[1] == 1:
            v = ints[4:4 + len(journal.PLAYER_FIELDS)]
            cities[ints[0]] = v[journal.PLAYER_FIELDS.index('cities')]
        if kind == 12:
            c = dict(zip(journal.COMBAT_FIELDS, ints))
            if c['attacker'] == 1 and c['defender_unit'] >= 0 and c['defender_final'] >= c['defender_max']:
                o['kill_' + ('barb' if c['defender'] == 63 else 'major' if c['defender'] < 22 else 'minor')] += 1
                if c['turn'] <= 100:
                    o['kill100_' + ('barb' if c['defender'] == 63 else 'other')] += 1
            if c['defender'] == 1 and c['defender_unit'] >= 0 and c['defender_final'] >= c['defender_max'] and str(c['defender_id']) in explorers:
                o['explorer_dead_by_' + ('barb' if c['attacker'] == 63 else 'major' if c['attacker'] < 22 else 'minor')] += 1
    for k in (2, 3, 4, 5):
        ts = [t for t, n in cities.items() if n >= k]
        o['city%d_turn' % k] = min(ts) if ts else 250
    return o


if __name__ == '__main__':
    base, arm = sys.argv[1], sys.argv[2]
    games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(R + '/h8-' + arm + '-*'))
    games = [g for g in games if os.path.exists(R + '/h8-%s-%s/journal.hj.gz' % (base, g))]
    with Pool(12) as p:
        rb = p.map(one, [R + '/h8-%s-%s' % (base, g) for g in games])
        ra = p.map(one, [R + '/h8-%s-%s' % (arm, g) for g in games])
    keys = sorted(set(k for r in rb + ra for k in r))
    print('%s vs %s, %d pairs' % (base, arm, len(games)))
    for k in keys:
        d = [a[k] - b[k] for b, a in zip(rb, ra)]
        m = sum(d) / len(d)
        se = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1) / len(d))
        mb = sum(b[k] for b in rb) / len(d)
        print('  %-26s %8.2f %8.2f %+7.2f +- %.2f' % (k, mb, mb + m, m, se))
