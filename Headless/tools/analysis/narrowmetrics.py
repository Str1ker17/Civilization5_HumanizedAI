import collections, glob, math, os, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'puzzles'))
import journal
from extract import puzzles

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(run):
    city_hits = collections.defaultdict(set)
    kills = []
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] != 1 or c['defender_id'] < 0:
            continue
        if c['attacker_unit'] == -1:
            city_hits[c['defender_id']].add(c['turn'])
        if c['defender_final'] >= c['defender_max']:
            kills.append((c['turn'], c['attacker'], c['attacker_id'], c['attacker_unit'], c['defender_id']))
    snaps = {}
    try:
        for s in puzzles(run, 1):
            snaps[s['turn']] = s['snapshot']
    except Exception:
        pass
    total = len(kills)
    city2 = sum(1 for t, o, a, u, d in kills if u == -1 and (t - 1) in city_hits[d])
    hidden = 0
    for t, o, a, u, d in kills:
        s = snaps.get(t)
        if u == -1 or s is None:
            continue
        cities = {(ci['x'], ci['y']) for ci in s['cities']}
        k = next((x for x in s['units'] if x['owner'] == o and x['id'] == a), None)
        if k and (k['x'], k['y']) in cities and not k['seen'] and k.get('ranged'):
            hidden += 1
    return total, city2, hidden


def stat(rb, ra, i):
    d = [a[i] - b[i] for b, a in zip(rb, ra)]
    m = sum(d) / len(d)
    sd = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1))
    return sum(b[i] for b in rb) / len(rb), sum(a[i] for a in ra) / len(ra), m, sd / math.sqrt(len(d))


base, arm = sys.argv[1], sys.argv[2]
games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(RUNS + '/h8-' + arm + '-*'))
games = [g for g in games if os.path.exists(RUNS + '/h8-%s-%s/journal.hj.gz' % (base, g))]
with Pool(6) as p:
    rb = p.map(one, [RUNS + '/h8-%s-%s' % (base, g) for g in games])
    ra = p.map(one, [RUNS + '/h8-%s-%s' % (arm, g) for g in games])
print('%s vs %s, %d pairs' % (base, arm, len(games)))
for i, name in ((0, 'killed in combat'), (1, 'killed by a city that also hit it the turn before'), (2, 'killed by a ranged unit inside a city, unseen at our turn start')):
    print('  %-62s %.2f %.2f %+.2f +- %.2f' % ((name,) + stat(rb, ra, i)))
