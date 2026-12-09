import collections, glob, math, os, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(run):
    hits = collections.defaultdict(set)
    killed = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] != 1 or c['defender_id'] < 0:
            continue
        key = (c['defender_id'], c['turn'])
        if c['attacker_unit'] == -1:
            hits[key].add(c['attacker_plot'])
        if c['defender_final'] >= c['defender_max']:
            killed[key] = c['attacker_unit'] == -1
    by_city = sum(1 for k, city in killed.items() if city)
    two = sum(1 for k, city in killed.items() if len(hits.get(k, ())) >= 2)
    return len(killed), by_city, two


base, arm = sys.argv[1], sys.argv[2]
games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(RUNS + '/h8-' + arm + '-*'))
games = [g for g in games if os.path.exists(RUNS + '/h8-%s-%s/journal.hj.gz' % (base, g))]
with Pool(6) as p:
    rb = p.map(one, [RUNS + '/h8-%s-%s' % (base, g) for g in games])
    ra = p.map(one, [RUNS + '/h8-%s-%s' % (arm, g) for g in games])
for i, name in ((0, 'killed in combat'), (1, 'killed by a city strike'), (2, 'killed after strikes from 2+ cities that turn')):
    d = [a[i] - b[i] for b, a in zip(rb, ra)]
    m = sum(d) / len(d)
    sd = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1))
    print('%-46s base %.2f rule %.2f diff %+.2f +- %.2f' % (name, sum(b[i] for b in rb) / len(rb), sum(a[i] for a in ra) / len(ra), m, sd / math.sqrt(len(d))))
print('pairs', len(games))
